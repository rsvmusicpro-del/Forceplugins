#include <cmath>
#include <cstdio>
#include <limits>
#include "sampler_taste.h"

int main() {
    // Signed PCM quantization must be odd-symmetric, including exact half steps.
    // This guards against a DC bias from floor(x + 0.5) on negative samples.
    using stratt::dsp::SamplerTaste;

    // The optimized 63-tap FIR must match the direct symmetric convolution
    // for every circular write position, including the zero-index wrap case.
    double symmetricCoefficients[63];
    for(int i=0;i<63;++i)
        symmetricCoefficients[i]=std::sin(0.19*i)+0.003*i;
    stratt::dsp::detail::symmetrizeFir63(symmetricCoefficients);
    float firCoefficients[63];
    for(int i=0;i<63;++i) {
        if(symmetricCoefficients[i]!=symmetricCoefficients[62-i]) return 23;
        firCoefficients[i]=static_cast<float>(symmetricCoefficients[i]);
    }
    for(int trial=0;trial<128;++trial) {
        float history[63];
        for(int i=0;i<63;++i)
            history[i]=static_cast<float>(std::sin(0.071*(i+trial*67))
                                         +0.2*std::cos(0.037*(i*3+trial)));
        for(int write=0;write<63;++write) {
            const int newest=write>0?write-1:62;
            float direct=0.0f;
            for(int tap=0;tap<63;++tap) {
                int index=newest-tap;
                if(index<0) index+=63;
                direct+=history[index]*firCoefficients[tap];
            }
            const float paired=stratt::dsp::detail::symmetricFir63(
                history,write,firCoefficients);
            if(!std::isfinite(paired)||std::fabs(direct-paired)>2.0e-6f)
                return 24;
        }
    }
    if (SamplerTaste::roundToNearest(0.5) != 1 ||
        SamplerTaste::roundToNearest(-0.5) != -1 ||
        SamplerTaste::roundToNearest(1.49) != 1 ||
        SamplerTaste::roundToNearest(-1.49) != -1 ||
        SamplerTaste::roundToNearest(2.5) != 3 ||
        SamplerTaste::roundToNearest(-2.5) != -3 ||
        SamplerTaste::roundToNearest(std::numeric_limits<double>::infinity()) != 0)
        return 21;
    for (int code=-32767; code<=32767; ++code) {
        if (SamplerTaste::roundToNearest(static_cast<double>(code)+0.5) !=
            -SamplerTaste::roundToNearest(-static_cast<double>(code)-0.5))
            return 22;
    }

    const double pi=3.14159265358979323846;
    const int count=96000;
    double input[count],wet[count];
    for(int i=0;i<count;++i)
        input[i]=0.72*std::sin(2.0*pi*997.0*i/48000.0)
                +0.16*std::sin(2.0*pi*9300.0*i/48000.0);

    stratt::dsp::SamplerTaste bypass;
    bypass.prepare(48000.0f);
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(input[i]);
        const float y=bypass.process(x,0.0f);
        const float expected=i>=62?static_cast<float>(input[i-62]):0.0f;
        if(std::fabs(y-expected)>1.0e-7f) return 1;
    }

    stratt::dsp::SamplerTaste colour;
    colour.prepare(48000.0f);
    double error=0.0,peak=0.0;
    for(int i=0;i<count;++i) {
        wet[i]=colour.process(static_cast<float>(input[i]),1.0f);
        if(!std::isfinite(wet[i])) return 2;
        const double delta=wet[i]-input[i];
        error+=delta*delta;
        peak=std::fmax(peak,std::fabs(wet[i]));
    }
    const double difference=std::sqrt(error/count);
    if(difference<0.035 || peak>1.25) return 3;

    stratt::dsp::SamplerTaste mid;
    mid.prepare(44100.0f);
    double midError=0.0;
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(0.6*std::sin(2.0*pi*440.0*i/44100.0));
        const double y=mid.process(x,0.5f);
        if(!std::isfinite(y)) return 4;
        const double d=y-x;
        midError+=d*d;
    }
    if(std::sqrt(midError/count)<0.005) return 5;

    const float rates[]={8000.0f,44100.0f,48000.0f,64000.0f,96000.0f,192000.0f};
    for(float sr:rates) {
        stratt::dsp::SamplerTaste instance;
        instance.prepare(sr);
        for(int i=0;i<sr*0.25f;++i) {
            const float x=0.8f*std::sin(static_cast<float>(2.0*pi*997.0*i/sr));
            const float y=instance.process(x,0.85f);
            if(!std::isfinite(y) || std::fabs(y)>1.5f) return 6;
        }
    }

    // The normalized amount boundary must saturate above 100% instead of
    // indexing beyond the precomputed [0..100] tables.
    stratt::dsp::SamplerTaste clampedAmount,fullAmount;
    clampedAmount.prepare(48000.0f); fullAmount.prepare(48000.0f);
    for(int i=0;i<4096;++i) {
        const float x=0.7f*std::sin(static_cast<float>(2.0*pi*1200.0*i/48000.0));
        const float yClamped=clampedAmount.process(x,2.0f,1.5f);
        const float yFull=fullAmount.process(x,1.0f,1.5f);
        if(!std::isfinite(yClamped)||yClamped!=yFull) return 17;
    }
    stratt::dsp::SamplerTaste hugeAmount,maximumAmount;
    hugeAmount.prepare(48000.0f); maximumAmount.prepare(48000.0f);
    for(int i=0;i<4096;++i) {
        const float x=0.6f*std::sin(static_cast<float>(2.0*pi*800.0*i/48000.0));
        const float yHuge=hugeAmount.process(x,std::numeric_limits<float>::max(),2.0f);
        const float yMax=maximumAmount.process(x,1.0f,2.0f);
        if(!std::isfinite(yHuge)||yHuge!=yMax) return 18;
    }

    // The decimator and interpolator each contribute 31 input-rate samples.
    // The dry compensation must therefore be 62 samples at every ratio; scaling
    // this delay by the downsample ratio causes a wet/dry comb-filtering offset.
    const float latencyRates[]={8000.0f,48000.0f,96000.0f,192000.0f};
    for(float sr:latencyRates) {
        stratt::dsp::SamplerTaste latency;
        latency.prepare(sr);
        for(int n=0;n<=62;++n) {
            latency.pushDry(n==0?1.0f:0.0f);
            const float expected=n==62?1.0f:0.0f;
            if(latency.delayedDry()!=expected) return 19;
        }
    }

    // Rapid bypass/re-enable must not leak the pre-bypass programme from
    // the latency-aligned dry ring while the reset wet path is still empty.
    stratt::dsp::SamplerTaste toggled;
    toggled.prepare(48000.0f);
    for(int i=0;i<512;++i) {
        const float x=0.65f*std::sin(static_cast<float>(2.0*pi*733.0*i/48000.0));
        if(!std::isfinite(toggled.process(x,1.0f))) return 10;
    }
    // Drain the fixed 62-sample delay while bypassed, then re-enable.
    for(int i=0;i<80;++i)
        if(!std::isfinite(toggled.process(0.0f,0.0f))) return 11;
    for(int i=0;i<16;++i)
        if(toggled.process(0.0f,0.0f)!=0.0f) return 12;
    for(int i=0;i<32;++i) {
        const float y=toggled.process(0.0f,0.5f);
        if(!std::isfinite(y) || std::fabs(y)>1.0e-7f) return 13;
    }

    stratt::dsp::SamplerTaste left,right,reference;
    left.prepare(48000.0f); right.prepare(48000.0f); reference.prepare(48000.0f);
    for(int i=0;i<8192;++i) {
        const float x=0.4f*std::sin(static_cast<float>(i*0.071));
        right.process(0.3f*std::cos(static_cast<float>(i*0.053)),0.9f);
        if(left.process(x,0.7f)!=reference.process(x,0.7f)) return 7;
    }


    // Sampler converter voicings are selectable and remain bounded/finite.
    double profileRms[4]={0,0,0,0};
    stratt::dsp::SamplerTaste profiles[4];
    for(int model=0;model<4;++model) profiles[model].prepare(48000.0f);
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(input[i]);
        for(int model=0;model<4;++model) {
            const float y=profiles[model].process(x,0.82f,model);
            if(!std::isfinite(y) || std::fabs(y)>1.5f) return 13;
            profileRms[model]+=static_cast<double>(y)*y;
        }
    }
    for(int model=0;model<4;++model) profileRms[model]=std::sqrt(profileRms[model]/count);
    if(std::fabs(profileRms[0]-profileRms[1])<1.0e-4 ||
       std::fabs(profileRms[1]-profileRms[2])<1.0e-4 ||
       std::fabs(profileRms[2]-profileRms[3])<1.0e-4) return 14;
    stratt::dsp::SamplerTaste samplerBypass;
    samplerBypass.prepare(48000.0f);
    const float bypassSample=0.31415927f;
    if(samplerBypass.process(bypassSample,0.0f,2)!=0.0f) return 15;
    for(int i=0;i<61;++i)
        if(samplerBypass.process(0.0f,0.0f,2)!=0.0f) return 19;
    if(samplerBypass.process(0.0f,0.0f,2)!=bypassSample) return 20;


    // Fractional model automation interpolates precomputed filter/quantizer tables without spikes.
    stratt::dsp::SamplerTaste moving;
    moving.prepare(48000.0f);
    float previous=0.0f;
    for(int i=0;i<12000;++i) {
        const float model=3.0f*static_cast<float>(i)/11999.0f;
        const float x=0.42f*std::sin(static_cast<float>(2.0*pi*997.0*i/48000.0));
        const float y=moving.process(x,0.78f,model);
        if(!std::isfinite(y)||std::fabs(y)>1.5f||std::fabs(y-previous)>0.5f) return 16;
        previous=y;
    }

    if(colour.process(std::numeric_limits<float>::quiet_NaN(),1.0f)!=0.0f) return 8;
    if(!std::isfinite(colour.process(0.25f,0.8f))) return 9;
    std::printf("Sampler Taste polyphase/IMA-ADPCM/TPT SVF OK; full-scale RMS delta %.5f\n",difference);
    return 0;
}
