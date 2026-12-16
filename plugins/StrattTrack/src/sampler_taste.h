// Sampler Taste: polyphase sample-rate reduction, IMA ADPCM and modelled converter/filter profiles.
// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include "dsp_numerics.h"

namespace stratt { namespace dsp {

class SamplerTaste {
public:
    // Symmetric round-to-nearest (ties away from zero) for signed PCM codes.
    // floor(x + 0.5) biases negative half-way values toward zero and can add
    // a small DC component to otherwise symmetric material.
    static int roundToNearest(double value) {
        if (!std::isfinite(value)) return 0;
        const double lo=static_cast<double>(std::numeric_limits<int>::min());
        const double hi=static_cast<double>(std::numeric_limits<int>::max());
        if (value<=lo) return std::numeric_limits<int>::min();
        if (value>=hi) return std::numeric_limits<int>::max();
        return static_cast<int>(std::round(value));
    }

    void prepare(float sampleRate) {
        const double sr=(std::isfinite(sampleRate)&&sampleRate>=8000.0f)?sampleRate:44100.0;
        ratio_ = sr >= 128000.0 ? 8 : (sr > 64000.0 ? 4 : 2);
        buildPolyphase();
        static const int bitReduction[4]={4,2,4,3};
        for (int model=0;model<4;++model) for (int i=0;i<=100;++i) {
            const double a=static_cast<double>(i)/100.0;
            const int legacyBits=12-(4*i)/100;
            const double bits=model==0?static_cast<double>(legacyBits):
                12.0-static_cast<double>(bitReduction[model])*a;
            quantizerScale_[model][i]=model==0?static_cast<float>(1u<<(legacyBits-1)):
                static_cast<float>(std::pow(2.0,bits-1.0));
            const double base=model==0?std::fmin(18000.0,sr*0.42):
                (model==1?std::fmin(16000.0,sr*0.42):(model==2?std::fmin(12000.0,sr*0.38):std::fmin(15000.0,sr*0.40)));
            const double depth=model==0?0.78:(model==1?0.48:(model==2?0.72:0.62));
            const double cutoff=base*(1.0-depth*std::pow(a,1.15));
            const double q=0.7071067811865476+(model==0?0.95:(model==1?0.35:(model==2?1.10:0.75)))*a;
            const double g=std::tan(3.14159265358979323846*cutoff/sr);
            const double k=1.0/q;
            const double denom=1.0+g*(g+k);
            svf_[model][i].a1=static_cast<float>(1.0/denom);
            svf_[model][i].a2=static_cast<float>(g/denom);
            svf_[model][i].a3=static_cast<float>(g*g/denom);
        }
        reset();
    }

    float process(float input,float amount,float model=0.0f) {
        if (!std::isfinite(input)) { reset(); return 0.0f; }
        pushDry(input);
        if (!std::isfinite(amount) || amount<=0.0f) {
            if (active_) resetWetDsp();
            return delayedDry();
        }
        // amount is a normalized 0..1 control. Clamp before converting it to
        // a lookup-table index; otherwise finite automation above 1 can index
        // beyond the 101-entry coefficient/quantizer tables.
        if (amount>1.0f) amount=1.0f;
        const int intensity=static_cast<int>(amount*100.0f+0.5f);
        model=std::isfinite(model)?std::fmax(0.0f,std::fmin(3.0f,model)):0.0f;
        const int modelLo=static_cast<int>(model);
        const int modelHi=modelLo<3?modelLo+1:modelLo;
        const float modelMix=model-static_cast<float>(modelLo);
        if (intensity<=0) { if (active_) resetWetDsp(); return delayedDry(); }
        active_=true;
        const float bounded=input>1.0f?1.0f:(input< -1.0f?-1.0f:input);
        pushInput(bounded);

        if (phase_==0) {
            // The 63-tap windowed-sinc decimator is symmetric. Pair samples
            // equidistant from its centre so 63 MACs become 32, a useful
            // reduction on the MPC/Force ARM targets. The centre tap is handled
            // once; ring indices need at most one wrap because the FIR is <2x
            // the history length.
            const int newest=inputWrite_>0?inputWrite_-1:kTaps-1;
            int centre=newest-kTaps/2;
            if (centre<0) centre+=kTaps;
            float decimated=inputHistory_[centre]*decimator_[kTaps/2];
            for (int i=0;i<kTaps/2;++i) {
                int newer=newest-i;
                int older=newest-(kTaps-1-i);
                if (newer<0) newer+=kTaps;
                if (older<0) older+=kTaps;
                decimated+=(inputHistory_[newer]+inputHistory_[older])*decimator_[i];
            }
            const int pcm=roundToNearest(static_cast<double>(decimated)*32767.0);
            const int16_t decoded=decodeIma(encodeIma(clamp16(pcm)));
            pushLowRate(static_cast<float>(decoded)*(1.0f/32768.0f));
        }

        float reconstructed=0.0f;
        for (int i=0;i<phaseTaps_;++i) {
            int index=lowWrite_-1-i;
            if (index<0) index+=kHistory;
            reconstructed+=lowHistory_[index]*interpolator_[phase_][i];
        }
        phase_=(phase_+1)%ratio_;

        // Converter-inspired word-length and analogue reconstruction profiles.
        // 0 retains the original 12->8 bit control law for preset compatibility.
        const float scale=quantizerScale_[modelLo][intensity]+
            (quantizerScale_[modelHi][intensity]-quantizerScale_[modelLo][intensity])*modelMix;
        const float pcm=static_cast<float>(roundToNearest(static_cast<double>(reconstructed)*scale))/scale;
        const SvfCoefficients& c0=svf_[modelLo][intensity];
        const SvfCoefficients& c1=svf_[modelHi][intensity];
        const float a1=c0.a1+(c1.a1-c0.a1)*modelMix;
        const float a2=c0.a2+(c1.a2-c0.a2)*modelMix;
        const float a3=c0.a3+(c1.a3-c0.a3)*modelMix;
        const float v3=pcm-ic2_;
        const float v1=a1*ic1_+a2*v3;
        const float v2=ic2_+a2*ic1_+a3*v3;
        ic1_=flushDenormal(2.0f*v1-ic1_);
        ic2_=flushDenormal(2.0f*v2-ic2_);
        if (!std::isfinite(v2)||!std::isfinite(ic1_)||!std::isfinite(ic2_)) {
            reset();
            return 0.0f;
        }

        // The wet path is deliberately strong at the top of the control range;
        // zero percent exits above before any converter/filter state is touched.
        const float wet=std::fmax(-1.25f,std::fmin(1.25f,v2));
        const float mix=static_cast<float>(intensity)*(1.0f/100.0f);
        const float dry=delayedDry();
        const float output=dry+(wet-dry)*mix;
        return std::isfinite(output)?flushDenormal(output):0.0f;
    }

    void reset() {
        resetDsp();
    }
    void resetDsp() {
        // A host reset clears the fixed-latency dry line as well as the wet path.
        std::memset(dryHistory_,0,sizeof(dryHistory_));
        dryWrite_=0;
        resetWetDsp();
    }
    void resetWetDsp() {
        // Keep the dry delay line running while the colour is bypassed. The
        // plugin advertises a fixed 62-sample latency, so clearing this ring on
        // automation would reintroduce an unreported, time-varying delay.
        std::memset(inputHistory_,0,sizeof(inputHistory_));
        std::memset(lowHistory_,0,sizeof(lowHistory_));
        inputWrite_=lowWrite_=phase_=0;
        active_=false;
        encoderPredictor_=decoderPredictor_=0;
        encoderStepIndex_=decoderStepIndex_=0;
        ic1_=ic2_=0.0f;
    }
    void pushDry(float x) {
        dryHistory_[dryWrite_]=x;
        dryWrite_=(dryWrite_+1)%kDryHistory;
    }
    float delayedDry() const {
        // The decimator and interpolator are each symmetric 63-tap FIRs at
        // the input/output rate. Their group delays are 31 + 31 samples,
        // independent of the integer rate-change ratio.
        const int delay=(kTaps-1);
        int index=dryWrite_-1-delay;
        while(index<0) index+=kDryHistory;
        return dryHistory_[index];
    }

private:
    static const int kTaps=63;
    static const int kHistory=32;
    static const int kMaxPhases=8;
    static const int kDryHistory=320;
    struct SvfCoefficients { float a1=1.0f,a2=0.0f,a3=0.0f; };

    void buildPolyphase() {
        double h[kTaps];
        double sum=0.0;
        const double cutoff=0.45/static_cast<double>(ratio_);
        for (int i=0;i<kTaps;++i) {
            const double m=static_cast<double>(i)-(kTaps-1)*0.5;
            const double x=2.0*cutoff*m;
            const double sinc=(std::fabs(x)<1.0e-12)?1.0:
                std::sin(3.14159265358979323846*x)/(3.14159265358979323846*x);
            const double window=0.42-0.5*std::cos(2.0*3.14159265358979323846*i/(kTaps-1))
                                      +0.08*std::cos(4.0*3.14159265358979323846*i/(kTaps-1));
            h[i]=2.0*cutoff*sinc*window;
            sum+=h[i];
        }
        for (int i=0;i<kTaps;++i) h[i]/=sum;
        // Make the mathematically even windowed-sinc kernel exactly symmetric
        // after floating-point evaluation. This enables a paired FIR dot
        // product in the decimator without changing its intended response.
        for (int i=0;i<kTaps/2;++i) {
            const double symmetric=0.5*(h[i]+h[kTaps-1-i]);
            h[i]=h[kTaps-1-i]=symmetric;
        }
        for (int i=0;i<kTaps;++i)
            decimator_[i]=static_cast<float>(h[i]);
        phaseTaps_=(kTaps+ratio_-1)/ratio_;
        std::memset(interpolator_,0,sizeof(interpolator_));
        for (int p=0;p<ratio_;++p)
            for (int k=0;k<phaseTaps_;++k) {
                const int tap=p+ratio_*k;
                if (tap<kTaps) interpolator_[p][k]=static_cast<float>(ratio_*h[tap]);
            }
    }

    void pushInput(float x) {
        inputHistory_[inputWrite_]=x;
        inputWrite_=(inputWrite_+1)%kTaps;
    }
    void pushLowRate(float x) {
        lowHistory_[lowWrite_]=x;
        lowWrite_=(lowWrite_+1)%kHistory;
    }
    static int16_t clamp16(int x) {
        return static_cast<int16_t>(x>32767?32767:(x< -32768?-32768:x));
    }

    int encodeIma(int16_t sample) {
        static const int stepTable[89]={
            7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
        static const int indexTable[16]={-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};
        const int step=stepTable[encoderStepIndex_];
        int diff=static_cast<int>(sample)-encoderPredictor_;
        int nibble=0;
        if(diff<0){nibble=8;diff=-diff;}
        int delta=step>>3;
        if(diff>=step){nibble|=4;diff-=step;delta+=step;}
        if(diff>=step>>1){nibble|=2;diff-=step>>1;delta+=step>>1;}
        if(diff>=step>>2){nibble|=1;delta+=step>>2;}
        encoderPredictor_+=(nibble&8)?-delta:delta;
        if(encoderPredictor_>32767)encoderPredictor_=32767;
        if(encoderPredictor_<-32768)encoderPredictor_=-32768;
        encoderStepIndex_+=indexTable[nibble];
        if(encoderStepIndex_<0)encoderStepIndex_=0;
        if(encoderStepIndex_>88)encoderStepIndex_=88;
        return nibble;
    }

    int16_t decodeIma(int nibble) {
        static const int stepTable[89]={
            7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
        static const int indexTable[16]={-1,-1,-1,-1,2,4,6,8,-1,-1,-1,-1,2,4,6,8};
        const int step=stepTable[decoderStepIndex_];
        int delta=step>>3;
        if(nibble&4)delta+=step;
        if(nibble&2)delta+=step>>1;
        if(nibble&1)delta+=step>>2;
        decoderPredictor_+=(nibble&8)?-delta:delta;
        if(decoderPredictor_>32767)decoderPredictor_=32767;
        if(decoderPredictor_<-32768)decoderPredictor_=-32768;
        decoderStepIndex_+=indexTable[nibble&15];
        if(decoderStepIndex_<0)decoderStepIndex_=0;
        if(decoderStepIndex_>88)decoderStepIndex_=88;
        return static_cast<int16_t>(decoderPredictor_);
    }

    int ratio_=2,phaseTaps_=32,inputWrite_=0,lowWrite_=0,phase_=0;
    float dryHistory_[kDryHistory]{};
    int dryWrite_=0;
    float inputHistory_[kTaps]{};
    float lowHistory_[kHistory]{};
    float decimator_[kTaps]{};
    float interpolator_[kMaxPhases][kHistory]{};
    SvfCoefficients svf_[4][101]{};
    float quantizerScale_[4][101]{};
    int encoderPredictor_=0,encoderStepIndex_=0,decoderPredictor_=0,decoderStepIndex_=0;
    bool active_=false;
    float ic1_=0.0f,ic2_=0.0f;
};

}} // namespace stratt::dsp
