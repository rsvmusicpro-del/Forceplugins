// SPDX-License-Identifier: MIT
// Mono-to-stereo decorrelator. The generated Side is always encoded as
// L = Mid + Side, R = Mid - Side, so a mono fold-down returns Mid exactly.
#pragma once

#include "dsp/biquad.h"
#include <cmath>

namespace stratt {
namespace dsp {

class StereoDoubler
{
public:
    void prepare(double sampleRate)
    {
        const double sr = std::isfinite(sampleRate) && sampleRate >= 8000.0
                        ? sampleRate : 44100.0;
        allpass_[0].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr, 240.0f, 0.7071f));
        allpass_[1].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr, 1100.0f, 0.7071f));
        allpass_[2].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr, 4300.0f, 0.7071f));
        sideHighpass_.setCoeffs(mpc::dsp::BiquadCoeffs::highpass(sr, 140.0f, 0.7071f));
        reset();
    }

    void reset()
    {
        for (int i = 0; i < 3; ++i) allpass_[i].reset();
        sideHighpass_.reset();
    }

    // Returns a bounded, decorrelated Side component for a mono Mid signal.
    // Parallel all-pass differences spread the effect across several bands;
    // the Side high-pass keeps the low end centred. No allocation or
    // coefficient/transcendental work occurs in process().
    float process(float mid)
    {
        if (!std::isfinite(mid)) mid = 0.0f;
        const float d0 = allpass_[0].process(mid);
        const float d1 = allpass_[1].process(mid);
        const float d2 = allpass_[2].process(mid);
        const float difference = ((mid - d0) + (mid - d1) + (mid - d2)) * (1.0f / 3.0f);
        const float side = sideHighpass_.process(0.60f * difference);
        return std::isfinite(side) ? side : 0.0f;
    }

private:
    mpc::dsp::Biquad allpass_[3];
    mpc::dsp::Biquad sideHighpass_;
};

} // namespace dsp
} // namespace stratt
