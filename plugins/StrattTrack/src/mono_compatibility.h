// SPDX-License-Identifier: MIT
// Small, allocation-free M/S compatibility primitives shared with unit tests.
#pragma once

namespace stratt {
namespace dsp {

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
