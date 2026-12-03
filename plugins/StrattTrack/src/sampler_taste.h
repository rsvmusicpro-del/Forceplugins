// Sampler Taste: deliberately subtle vintage-converter texture.
// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include "dsp_numerics.h"

namespace stratt { namespace dsp {

class SamplerTaste {
public:
    void prepare(float sampleRate) {
        const double sr=(std::isfinite(sampleRate)&&sampleRate>=8000.0f)?sampleRate:44100.0;
        // Gentle reconstruction-era top rounding; coefficient is prepared off the audio loop.
        hfAlpha_=static_cast<float>(1.0-std::exp(-2.0*3.14159265358979323846*14500.0/sr));
        dcPole_=static_cast<float>(std::exp(-2.0*3.14159265358979323846*4.0/sr));
        reset();
    }
    float process(float input,float amount) {
        if(!std::isfinite(input)) { reset(); return 0.0f; }
        if(!std::isfinite(amount)||amount<=0.0f) { reset(); return input; }
        amount=amount>=1.0f?1.0f:amount;
        // 16-bit clean end to a restrained 12-bit vintage-sampler setting.
        // Quantization is intentional colour, not an always-on reduction in fidelity.
        const float scale=32768.0f-30720.0f*amount;
        const float bounded=input>16.0f?16.0f:(input< -16.0f?-16.0f:input);
        const float scaled=bounded*scale;
        const float quantized=std::floor(scaled+0.5f)/scale;
        float reconstructed=hfState_+hfAlpha_*(quantized-hfState_);
        if(!std::isfinite(reconstructed)) { reset(); return 0.0f; }
        hfState_=flushDenormal(reconstructed);
        // A restrained asymmetric transfer adds low-order body without hard clipping.
        const float driven=reconstructed/(1.0f+0.035f*amount*std::fabs(reconstructed))
                          +0.006f*amount*reconstructed*reconstructed;
        // Remove the DC component introduced by the even-harmonic term.
        const float dcBlocked=driven-previousInput_+dcPole_*previousOutput_;
        previousInput_=driven;
        previousOutput_=std::isfinite(dcBlocked)?flushDenormal(dcBlocked):0.0f;
        const float wet=previousOutput_;
        const float output=input+(wet-input)*amount;
        return std::isfinite(output)?flushDenormal(output):0.0f;
    }
    void reset() { hfState_=previousInput_=previousOutput_=0.0f; }
private:
    float hfAlpha_=0.85f,dcPole_=0.999f;
    float hfState_=0.0f,previousInput_=0.0f,previousOutput_=0.0f;
};

}} // namespace stratt::dsp
