// Stereo-linked adaptive clarity control for StrattTrack.
// A restrained dynamic bell-band attenuator follows the 3.2 kHz presence region.
// The detector is stereo-linked RMS (power-domain); attack/release coefficients are prepared
// outside the audio callback. At zero amount this stage is sample-transparent.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>

namespace stratt { namespace dsp {

class ClarityDynamics {
    struct Bandpass {
        double b0=0.0, b1=0.0, b2=0.0, a1=0.0, a2=0.0;
        double z1=0.0, z2=0.0;
        void design(double sr, double frequency, double q) {
            const double w=6.28318530717958647692*frequency/sr;
            const double c=std::cos(w), sn=std::sin(w);
            const double alpha=sn/(2.0*q), a0=1.0+alpha;
            b0=alpha/a0; b1=0.0; b2=-alpha/a0;
            a1=-2.0*c/a0; a2=(1.0-alpha)/a0;
            reset();
        }
        double process(double x) {
            const double y=b0*x+z1;
            const double n1=b1*x-a1*y+z2;
            const double n2=b2*x-a2*y;
            if(!std::isfinite(y)||!std::isfinite(n1)||!std::isfinite(n2)) {
                reset(); return 0.0;
            }
            z1=std::fabs(n1)<1.0e-30?0.0:n1;
            z2=std::fabs(n2)<1.0e-30?0.0:n2;
            return y;
        }
        void reset() { z1=z2=0.0; }
    };

public:
    void prepare(double sampleRate) {
        const double sr=(std::isfinite(sampleRate)&&sampleRate>=8000.0&&sampleRate<=384000.0)
                      ?sampleRate:44100.0;
        const double centre=std::min(3200.0,0.32*sr);
        left_.design(sr,centre,0.80);
        right_.design(sr,centre,0.80);
        attack_=std::exp(-1.0/(0.0015*sr));
        release_=std::exp(-1.0/(0.090*sr));
        powerAverageAlpha_=1.0-std::exp(-1.0/(0.005*sr));
        if(!std::isfinite(attack_)||attack_<0.0||attack_>=1.0) attack_=0.0;
        if(!std::isfinite(release_)||release_<0.0||release_>=1.0) release_=0.0;
        active_=false;
        resetEnvelope();
    }

    void reset() {
        active_=false;
        left_.reset(); right_.reset(); resetEnvelope();
    }

    void process(float& left, float& right, float amount) {
        if(!std::isfinite(left)||!std::isfinite(right)) {
            reset();
            if(!std::isfinite(left)) left=0.0f;
            if(!std::isfinite(right)) right=0.0f;
            return;
        }
        amount=std::isfinite(amount)?std::max(0.0f,std::min(1.0f,amount)):0.0f;
        // A fully bypassed adaptive stage must not keep running its detector.
        // Clear its histories so re-engagement starts from the current programme,
        // rather than inheriting a stale envelope accumulated while bypassed.
        if(amount<=1.0e-6f) {
            // Clear detector and filter memory once when leaving the active path.
            // Repeating the same reset on every bypassed sample only adds stores.
            if(active_) reset();
            return;
        }
        active_=true;
        const double bandL=left_.process(static_cast<double>(left));
        const double bandR=right_.process(static_cast<double>(right));
        const double detectorPower=std::max(bandL*bandL,bandR*bandR);
        // Average power over several cycles before taking its square root; an
        // attack/release follower alone would track sine-wave peaks, not RMS.
        powerAverage_+=powerAverageAlpha_*(detectorPower-powerAverage_);
        if(!std::isfinite(powerAverage_)||powerAverage_<0.0) powerAverage_=0.0;
        const double detectorRms=std::sqrt(powerAverage_);
        const double coefficient=detectorRms>envelope_?attack_:release_;
        envelope_=coefficient*envelope_+(1.0-coefficient)*detectorRms;
        if(!std::isfinite(envelope_)||envelope_<0.0) envelope_=0.0;
        // Match the former 0.16-peak threshold in RMS units. The power-domain
        // detector is less sensitive to isolated peaks and avoids grainy gain chatter.
        // Reduction asymptotes to 22% (about 2.15 dB) at high level.
        constexpr double thresholdRms=0.1131370849898476;
        const double over=std::max(0.0,envelope_-thresholdRms);
        const double normalized=over/(envelope_+thresholdRms+1.0e-20);
        const double reduction=0.22*static_cast<double>(amount)*normalized;
        const double outL=static_cast<double>(left)-reduction*bandL;
        const double outR=static_cast<double>(right)-reduction*bandR;
        left=toFiniteFloat(outL);
        right=toFiniteFloat(outR);
    }

    double envelope() const { return envelope_; }

private:
    // A finite double can still overflow when narrowed to float. Keep malformed
    // full-scale transients finite at the plugin boundary instead of emitting Inf.
    static float toFiniteFloat(double value) {
        if(!std::isfinite(value)) return 0.0f;
        const double limit=static_cast<double>(std::numeric_limits<float>::max());
        return static_cast<float>(std::max(-limit,std::min(limit,value)));
    }
    void resetEnvelope() { powerAverage_=envelope_=0.0; }
    Bandpass left_,right_;
    double attack_=0.0,release_=0.0,powerAverageAlpha_=0.0,powerAverage_=0.0,envelope_=0.0;
    bool active_=false;
};

}} // namespace stratt::dsp
