// SPDX-License-Identifier: MIT
#include <cmath>
#include <limits>
#include "dsp/biquad.h"
// Small, allocation-free M/S compatibility primitives shared with unit tests.
#pragma once

namespace stratt {
namespace dsp {

// Normalized cross-correlation with an explicit mean-square activity floor.
// Invalid/quiet windows are neutral instead of producing unstable ratios.
inline float normalizedCorrelation(float cross, float powerL, float powerR,
                                   float minimumPower)
{
    if (!std::isfinite(cross) || !std::isfinite(powerL) ||
        !std::isfinite(powerR) || !std::isfinite(minimumPower) ||
        minimumPower < 0.0f || !(powerL > 0.0f) || !(powerR > 0.0f) ||
        !(powerL > minimumPower) || !(powerR > minimumPower))
        return 0.0f;
    const double denominator = std::sqrt(
        static_cast<double>(powerL) * static_cast<double>(powerR));
    if (!(denominator > 0.0) || !std::isfinite(denominator)) return 0.0f;
    const double rho = static_cast<double>(cross) / denominator;
    if (!std::isfinite(rho)) return 0.0f;
    return static_cast<float>(rho < -1.0 ? -1.0 : (rho > 1.0 ? 1.0 : rho));
}

// A soft-knee negative-correlation guard for the INPUT-page Correlation control.
// Mild phase differences are left alone; stronger anti-correlation progressively
// narrows Side, reaching full requested depth only at severe negative rho.

 // Covariance-bounded Width expansion. Feed this helper the covariance of the
 // complete post-Bass-Mono signal because Width expands the complete Side band.
 // Narrowing and neutral width remain exactly unchanged. Mean-square powers are
 // smoothed detector values; call once per DSP chunk.
inline float monoSafeWidthGain(float requestedWidth, float powerL, float powerR,
                               float cross, float minimumPower)
{
    if (!std::isfinite(requestedWidth)) requestedWidth = 1.0f;
    if (requestedWidth < 0.0f) requestedWidth = 0.0f;
    if (requestedWidth > 2.0f) requestedWidth = 2.0f;
    if (requestedWidth <= 1.0f) return requestedWidth;
    // Corrupted detector state must fail closed: do not let NaN/Inf or
    // impossible negative powers authorize stereo expansion. A genuinely
    // quiet but otherwise valid window remains neutral and may retain the
    // user's requested width.
    if (!std::isfinite(powerL) || !std::isfinite(powerR) ||
        !std::isfinite(cross) || !std::isfinite(minimumPower) ||
        minimumPower < 0.0f || powerL < 0.0f || powerR < 0.0f)
        return 1.0f;
    // Validate the covariance matrix before the quiet-window shortcut.
    // Even sub-floor powers must not let an impossible cross term authorize
    // expansion: that state indicates corrupted detector memory.
    const double sum = static_cast<double>(powerL) + powerR;
    const double midPower = 0.25 * (sum + 2.0 * static_cast<double>(cross));
    const double sidePower = 0.25 * (sum - 2.0 * static_cast<double>(cross));
    if (!std::isfinite(midPower) || !std::isfinite(sidePower) ||
        midPower < 0.0 || sidePower < 0.0)
        return 1.0f;
    // Only a genuinely quiet, physically valid stereo window is neutral.
    // One quiet channel is not: its covariance can still be driven negative
    // by M/S expansion.
    if (powerL <= minimumPower && powerR <= minimumPower)
        return requestedWidth;
    if (midPower <= static_cast<double>(minimumPower))
        return 1.0f;
    // Only exact zero Side is immune to expansion. A merely sub-floor Side
    // component can still exceed Mid after a 200% gain and reverse covariance.
    if (sidePower == 0.0)
        return requestedWidth;

    // E[L'R'] = Pmid - gain^2 * Pside. The ceiling keeps this non-negative
    // when the input covariance is non-negative; negative covariance is not
    // made worse because expansion is capped to unity in that case.
    const double maximumGain = std::sqrt(midPower / sidePower);
    if (!std::isfinite(maximumGain)) return 1.0f;
    const double safeMaximum = std::fmax(1.0, std::fmin(2.0, maximumGain));
    return static_cast<float>(std::fmin(static_cast<double>(requestedWidth), safeMaximum));
}

// Joint safety for the three independently shaped Side bands. The limit is
// the larger of the neutral-width Side power and Mid power: ordinary correlated
// material may expand up to the mono-safe boundary, while already Side-dominant
// material is never made less mono-compatible by the multiband controls.
// Powers are smoothed by the caller; this helper is deterministic and allocation-free.
inline float imagerBandSafetyGain(float midPower, float neutralSidePower,
                                  float processedSidePower, float minimumPower)
{
    if (!std::isfinite(midPower) || !std::isfinite(neutralSidePower) ||
        !std::isfinite(processedSidePower) || !std::isfinite(minimumPower) ||
        midPower < 0.0f || neutralSidePower < 0.0f ||
        processedSidePower < 0.0f || minimumPower < 0.0f)
        return 1.0f;
    const double allowedPower = std::fmax(
        static_cast<double>(midPower), static_cast<double>(neutralSidePower));
    const double processedPower = static_cast<double>(processedSidePower);
    if (processedPower <= static_cast<double>(minimumPower) ||
        processedPower <= allowedPower)
        return 1.0f;
    if (allowedPower <= 0.0) return 0.0f;
    const double gain = std::sqrt(allowedPower / processedPower);
    if (!std::isfinite(gain)) return 1.0f;
    return static_cast<float>(gain < 0.0 ? 0.0 : (gain > 1.0 ? 1.0 : gain));
}

inline float correlationSideGain(float correlation, float amount)
{
    if (!(amount > 0.0f) || !(correlation >= -1.0f && correlation <= 1.0f))
        return 1.0f;
    const float depth = amount < 1.0f ? amount : 1.0f;
    const float kneeStart = 0.15f;
    const float kneeEnd = 0.90f;
    float t = (-correlation - kneeStart) / (kneeEnd - kneeStart);
    if (t <= 0.0f) return 1.0f;
    if (t >= 1.0f) return 1.0f - depth;
    // Smoothstep has zero slope at both ends, avoiding an audible width kink.
    t = t * t * (3.0f - 2.0f * t);
    return 1.0f - depth * t;
}

// Split the requested Side attenuation around downstream channel-local
// nonlinear stages. The two square-root gains multiply to the requested gain
// in a linear path, while the final stage also catches Side regenerated by
// asymmetric colour histories and output balance. Off remains bit-transparent.
inline float monoCompatibilityStageGain(float mode, float target)
{
    if (!(mode >= 0.5f)) return 1.0f;
    if (!std::isfinite(target)) target = 1.0f;
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;
    return std::sqrt(target);
}

inline float monoCompatibilityTarget(float mode, float correlation,
                                      bool correlationActive, float threshold)
{
    if (mode >= 1.5f) return 0.0f;
    if (mode >= 0.5f && correlationActive && correlation <= -threshold) {
        const float span = (1.0f - threshold) > 1.0e-4f
                         ? (1.0f - threshold) : 1.0e-4f;
        const float target = (1.0f + correlation) / span;
        if (target <= 0.0f) return 0.0f;
        if (target >= 1.0f) return 1.0f;
        return target;
    }
    return 1.0f;
}

// Scale only Side; Mid and therefore the mono fold-down remain unchanged.
// Keep the M/S matrix in double precision until the float output boundary:
// this is the final stereo-safety stage, where cancellation in L-R is most
// audible on narrow/anti-phase material and should not accumulate float error.
// Asymmetric smoothing: engage protection promptly, then restore width gently.
inline float smoothMonoSideGain(float current, float target,
                                float engageAlpha, float releaseAlpha)
{
    // This state is a gain, not an unrestricted M/S width value. Fail safely
    // to unity on corrupted state/target and never let malformed coefficients
    // inject NaN, overshoot, or an inverted Side polarity into the audio path.
    if (!std::isfinite(current)) current = 1.0f;
    if (!std::isfinite(target)) target = 1.0f;
    if (!std::isfinite(engageAlpha)) engageAlpha = 0.0f;
    if (!std::isfinite(releaseAlpha)) releaseAlpha = 0.0f;
    if (current < 0.0f) current = 0.0f;
    if (current > 1.0f) current = 1.0f;
    if (target < 0.0f) target = 0.0f;
    if (target > 1.0f) target = 1.0f;
    if (engageAlpha < 0.0f) engageAlpha = 0.0f;
    if (engageAlpha > 1.0f) engageAlpha = 1.0f;
    if (releaseAlpha < 0.0f) releaseAlpha = 0.0f;
    if (releaseAlpha > 1.0f) releaseAlpha = 1.0f;
    const float alpha = target < current ? engageAlpha : releaseAlpha;
    const float result = current + alpha * (target - current);
    return std::isfinite(result) ? (result < 0.0f ? 0.0f : (result > 1.0f ? 1.0f : result)) : 1.0f;
}

inline void applyMonoSideGain(float& left, float& right, float sideGain)
{
    // This primitive sits on several stereo-image paths. Contain malformed
    // samples locally so one NaN/Inf cannot poison both output channels or
    // the detector state downstream. Width is intentionally allowed above
    // unity, but its supported control range is 0..200%.
    const double l = std::isfinite(left) ? static_cast<double>(left) : 0.0;
    const double r = std::isfinite(right) ? static_cast<double>(right) : 0.0;
    const double gain = std::isfinite(sideGain)
                      ? (sideGain < 0.0f ? 0.0 : (sideGain > 2.0f ? 2.0 : sideGain))
                      : 1.0;
    const double mid = 0.5 * (l + r);
    const double side = 0.5 * (l - r) * gain;
    const double maxFloat = static_cast<double>(std::numeric_limits<float>::max());
    const double outL = mid + side;
    const double outR = mid - side;
    left = static_cast<float>(std::fmax(-maxFloat, std::fmin(maxFloat, outL)));
    right = static_cast<float>(std::fmax(-maxFloat, std::fmin(maxFloat, outR)));
}


 // Mono-to-stereo decorrelator. The generated Side is always encoded as
 // L = Mid + Side, R = Mid - Side, so the immediate mono fold-down is Mid.
 // Parallel all-pass differences spread the effect across several bands;
 // the Side high-pass keeps low frequencies centred.
 class StereoDoubler
 {
 public:
     void prepare(double sampleRate)
     {
         const double sr=std::isfinite(sampleRate)&&sampleRate>=8000.0?sampleRate:44100.0;
         allpass_[0].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr,240.0f,0.7071f));
         allpass_[1].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr,1100.0f,0.7071f));
         allpass_[2].setCoeffs(mpc::dsp::BiquadCoeffs::allpass(sr,4300.0f,0.7071f));
         sideHighpass_.setCoeffs(mpc::dsp::BiquadCoeffs::highpass(sr,140.0f,0.7071f));
         reset();
     }

     void reset()
     {
         for(int i=0;i<3;++i) allpass_[i].reset();
         sideHighpass_.reset();
     }

     // Fixed-cost, allocation-free sample processing. Coefficients are only
     // designed in prepare(); malformed input cannot poison recursive state.
     float process(float mid)
     {
         if(!std::isfinite(mid)) mid=0.0f;
         const float d0=allpass_[0].process(mid);
         const float d1=allpass_[1].process(mid);
         const float d2=allpass_[2].process(mid);
         const float difference=((mid-d0)+(mid-d1)+(mid-d2))*(1.0f/3.0f);
         const float side=sideHighpass_.process(0.60f*difference);
         return std::isfinite(side)?side:0.0f;
     }

 private:
     mpc::dsp::Biquad allpass_[3];
     mpc::dsp::Biquad sideHighpass_;
 };

} // namespace dsp
} // namespace stratt
