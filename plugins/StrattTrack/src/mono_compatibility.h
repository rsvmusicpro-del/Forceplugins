// SPDX-License-Identifier: MIT
#include <cmath>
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
    if (!(target < current)) return current + releaseAlpha * (target - current);
    return current + engageAlpha * (target - current);
}

inline void applyMonoSideGain(float& left, float& right, float sideGain)
{
    const double l = static_cast<double>(left);
    const double r = static_cast<double>(right);
    const double mid = 0.5 * (l + r);
    const double side = 0.5 * (l - r) * static_cast<double>(sideGain);
    left = static_cast<float>(mid + side);
    right = static_cast<float>(mid - side);
}

} // namespace dsp
} // namespace stratt
