// BS.1770-style K-weighted loudness and 4x inter-sample peak estimation.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace stratt { namespace dsp {

static const float kTruePeakPhaseCoefficients[3][12]={
    {0.000000000000f,0.002306552766f,-0.014543297437f,0.052765519365f,
     -0.156201718926f,0.615672944232f,0.615672944232f,-0.156201718926f,
      0.052765519365f,-0.014543297437f,0.002306552766f,0.000000000000f},
    {0.000000000000f,0.001741399363f,-0.011167577447f,0.041804122441f,
     -0.133652922041f,0.877993837964f,0.292664612655f,-0.095466372886f,
      0.034203372906f,-0.009678567121f,0.001558094167f,0.000000000000f},
    {0.000000000000f,-0.002110636407f,0.014114549522f,-0.057480556242f,
      0.238223493619f,0.938963800843f,-0.187792760169f,0.079407831206f,
     -0.030951068746f,0.009132943808f,-0.001507597434f,0.000000000000f}
};

class TruePeakMeter {
public:
    void reset() {
        for(int ch=0;ch<2;++ch)
            for(int i=0;i<12;++i) history_[ch][i]=0.0f;
        write_=0;
        blockPeak_.store(0.0f,std::memory_order_relaxed);
        resetPending_.store(true,std::memory_order_release);
    }

    void process(float left,float right) {
        if(!std::isfinite(left)||!std::isfinite(right)) {
            for(int ch=0;ch<2;++ch)
                for(int i=0;i<12;++i) history_[ch][i]=0.0f;
            write_=0;
            return;
        }
        history_[0][write_]=left;
        history_[1][write_]=right;
        float peak=std::max(std::fabs(left),std::fabs(right));
        // The middle phase coincides with an already-counted sample. The
        // remaining phases estimate the three inter-sample positions per
        // interval using a 12-tap Blackman windowed-sinc kernel with 5.5-sample
        // group delay. The detector delays only its display, never the audio.
        for(int phase=0;phase<3;++phase) {
            for(int ch=0;ch<2;++ch) {
                float value=0.0f;
                for(int tap=1;tap<11;++tap) {
                    const int index=(write_+12-tap)%12;
                    value+=kTruePeakPhaseCoefficients[phase][tap]*history_[ch][index];
                }
                peak=std::max(peak,std::fabs(value));
            }
        }
        write_=(write_+1)%12;
        float observed=blockPeak_.load(std::memory_order_relaxed);
        while(peak>observed&&!blockPeak_.compare_exchange_weak(
              observed,peak,std::memory_order_release,std::memory_order_relaxed)) {}
    }

    float takePeak() { return blockPeak_.exchange(0.0f,std::memory_order_acq_rel); }
    bool consumeReset() { return resetPending_.exchange(false,std::memory_order_acq_rel); }

private:
    float history_[2][12]{};
    int write_=0;
    std::atomic<float> blockPeak_{0.0f};
    std::atomic<bool> resetPending_{false};
};

class LoudnessMeter {
    struct Biquad {
        double b0=1.0,b1=0.0,b2=0.0,a1=0.0,a2=0.0,z1=0.0,z2=0.0;
        void set(double nb0,double nb1,double nb2,double a0,double na1,double na2) {
            if(!std::isfinite(a0)||std::fabs(a0)<1.0e-20) return;
            b0=nb0/a0; b1=nb1/a0; b2=nb2/a0; a1=na1/a0; a2=na2/a0;
            reset();
        }
        void reset(){z1=z2=0.0;}
        float process(float input) {
            const double x=std::isfinite(input)?input:0.0;
            const double y=b0*x+z1;
            z1=b1*x-a1*y+z2;
            z2=b2*x-a2*y;
            if(!std::isfinite(y)||!std::isfinite(z1)||!std::isfinite(z2)) {
                reset(); return 0.0f;
            }
            return static_cast<float>(y);
        }
    };
    struct KWeighting {
        Biquad shelf,highpass;
        static void from48k(Biquad& filter,double b0,double b1,double b2,double a1,double a2,double sr) {
            // Invert the tabulated 48 kHz bilinear transform to its analog
            // prototype, then map that same prototype at the requested rate.
            const double r=sr/48000.0,r2=r*r;
            const double n2=b0-b1+b2,n1=2.0*(b0-b2),n0=b0+b1+b2;
            const double d2=1.0-a1+a2,d1=2.0*(1.0-a2),d0=1.0+a1+a2;
            const double nb0=n2*r2+n1*r+n0;
            const double nb1=-2.0*n2*r2+2.0*n0;
            const double nb2=n2*r2-n1*r+n0;
            const double da0=d2*r2+d1*r+d0;
            const double da1=-2.0*d2*r2+2.0*d0;
            const double da2=d2*r2-d1*r+d0;
            filter.set(nb0,nb1,nb2,da0,da1,da2);
        }
        void prepare(double sr) {
            // ITU-R BS.1770-4 Table 1/2: canonical 48 kHz K-weighting pair.
            // Re-map the same analog prototypes for every other sample rate.
            from48k(shelf,1.53512485958697,-2.69169618940638,1.19839281085285,
                    -1.69065929318241,0.73248077421585,sr);
            from48k(highpass,1.0,-2.0,1.0,-1.99004745483398,0.99007225036621,sr);
        }
        void reset(){shelf.reset();highpass.reset();}
        float process(float x){return highpass.process(shelf.process(x));}
    };

public:
    void prepare(float sampleRate) {
        const double sr=std::isfinite(sampleRate)&&sampleRate>=8000.0f
            ?sampleRate:44100.0;
        channels_[0].prepare(sr); channels_[1].prepare(sr);
        blockSamples_=std::max(1,static_cast<int>(std::lround(sr*0.1)));
        reset();
    }

    // Audio-thread-only producer. The worker owns all windowing, gating,
    // histogram and logarithm work; the callback only filters and queues energy.
    void reset() {
        channels_[0].reset(); channels_[1].reset();
        energySum_=0.0; samplesInBlock_=0;
        momentaryLufs_.store(-120.0f,std::memory_order_relaxed);
        shortTermLufs_.store(-120.0f,std::memory_order_relaxed);
        integratedLufs_.store(-120.0f,std::memory_order_release);
        resetBoundary_.store(writeIndex_.load(std::memory_order_acquire),std::memory_order_release);
        resetGeneration_.fetch_add(1,std::memory_order_release);
    }

    void process(float left,float right) {
        const double l=channels_[0].process(left),r=channels_[1].process(right);
        energySum_+=l*l+r*r;
        if(++samplesInBlock_>=blockSamples_) {
            const double blockEnergy=energySum_/static_cast<double>(samplesInBlock_);
            energySum_=0.0; samplesInBlock_=0;
            const std::uint32_t write=writeIndex_.load(std::memory_order_relaxed);
            const std::uint32_t read=readIndex_.load(std::memory_order_acquire);
            if(static_cast<std::uint32_t>(write-read)<kQueueCapacity) {
                blockQueue_[write&(kQueueCapacity-1)]=blockEnergy;
                writeIndex_.store(write+1,std::memory_order_release);
            }
        }
    }

    // Meter-thread-only consumer. Safe to call at the existing 33 ms UI cadence.
    void update() {
        std::uint32_t generation=resetGeneration_.load(std::memory_order_acquire);
        if(generation!=workerGeneration_) resetWorker(generation);
        std::uint32_t read=readIndex_.load(std::memory_order_relaxed);
        const std::uint32_t write=writeIndex_.load(std::memory_order_acquire);
        while(read!=write) {
            if(resetGeneration_.load(std::memory_order_acquire)!=workerGeneration_) {
                generation=resetGeneration_.load(std::memory_order_acquire);
                resetWorker(generation);
                return;
            }
            processBlock(blockQueue_[read&(kQueueCapacity-1)]);
            ++read;
        }
        if(resetGeneration_.load(std::memory_order_acquire)!=workerGeneration_) {
            generation=resetGeneration_.load(std::memory_order_acquire);
            resetWorker(generation);
            return;
        }
        readIndex_.store(read,std::memory_order_release);
    }

    float momentaryLufs() const { return momentaryLufs_.load(std::memory_order_acquire); }
    float shortTermLufs() const { return shortTermLufs_.load(std::memory_order_acquire); }
    float integratedLufs() const { return integratedLufs_.load(std::memory_order_acquire); }

private:
    static const std::uint32_t kQueueCapacity=128;
    static double lufsFromEnergy(double energy) {
        return energy>1.0e-20&&std::isfinite(energy)
            ?-0.691+10.0*std::log10(energy):-120.0;
    }

    void resetWorker(std::uint32_t generation) {
        historyIndex_=historyCount_=0;
        for(int i=0;i<30;++i) blockHistory_[i]=0.0;
        for(int i=0;i<941;++i) { histogramEnergy_[i]=0.0; histogramCount_[i]=0; }
        absoluteEnergy_=0.0; absoluteCount_=0;
        workerGeneration_=generation;
        readIndex_.store(resetBoundary_.load(std::memory_order_acquire),std::memory_order_release);
        momentaryLufs_.store(-120.0f,std::memory_order_release);
        shortTermLufs_.store(-120.0f,std::memory_order_release);
        integratedLufs_.store(-120.0f,std::memory_order_release);
    }

    void processBlock(double energy) {
        blockHistory_[historyIndex_]=energy;
        historyIndex_=(historyIndex_+1)%30;
        if(historyCount_<30) ++historyCount_;
        if(historyCount_<4) return;

        double momentaryEnergy=0.0;
        for(int i=0;i<4;++i) momentaryEnergy+=blockHistory_[(historyIndex_+30-1-i)%30];
        momentaryEnergy*=0.25;
        const double momentary=lufsFromEnergy(momentaryEnergy);
        momentaryLufs_.store(static_cast<float>(momentary),std::memory_order_release);
        if(momentary>=-70.0) {
            const int bin=std::max(0,std::min(940,static_cast<int>((momentary+70.0)*10.0)));
            histogramEnergy_[bin]+=momentaryEnergy;
            ++histogramCount_[bin];
            absoluteEnergy_+=momentaryEnergy;
            ++absoluteCount_;
            updateIntegrated();
        }

        if(historyCount_>=30) {
            double shortEnergy=0.0;
            for(int i=0;i<30;++i) shortEnergy+=blockHistory_[i];
            shortTermLufs_.store(static_cast<float>(lufsFromEnergy(shortEnergy/30.0)),
                                 std::memory_order_release);
        }
    }

    void updateIntegrated() {
        if(absoluteCount_==0||!(absoluteEnergy_>0.0)) {
            integratedLufs_.store(-120.0f,std::memory_order_release);
            return;
        }
        const double ungated=lufsFromEnergy(absoluteEnergy_/static_cast<double>(absoluteCount_));
        const double relativeGate=std::max(-70.0,ungated-10.0);
        double energy=0.0;
        std::uint64_t count=0;
        for(int i=0;i<941;++i) {
            const double binCentre=-70.0+(static_cast<double>(i)+0.5)*0.1;
            if(binCentre>=relativeGate) {
                energy+=histogramEnergy_[i];
                count+=histogramCount_[i];
            }
        }
        const double result=count>0?lufsFromEnergy(energy/static_cast<double>(count)):-120.0;
        integratedLufs_.store(static_cast<float>(result),std::memory_order_release);
    }

    KWeighting channels_[2];
    int blockSamples_=4410,samplesInBlock_=0;
    double energySum_=0.0;
    double blockQueue_[kQueueCapacity]{};
    std::atomic<std::uint32_t> writeIndex_{0},readIndex_{0},resetGeneration_{0},resetBoundary_{0};
    std::uint32_t workerGeneration_=0;
    int historyIndex_=0,historyCount_=0;
    double blockHistory_[30]{};
    double histogramEnergy_[941]{};
    std::uint64_t histogramCount_[941]{};
    double absoluteEnergy_=0.0;
    std::uint64_t absoluteCount_=0;
    std::atomic<float> momentaryLufs_{-120.0f},shortTermLufs_{-120.0f},integratedLufs_{-120.0f};
};

}} // namespace stratt::dsp
