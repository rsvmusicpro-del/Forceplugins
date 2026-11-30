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
// Asymmetric smoothing: engage protection promptly, then restore width gently.
// This avoids audible image pumping when the correlation estimate hovers near its threshold.
inline float smoothMonoSideGain(float current, float target,
                                float engageAlpha, float releaseAlpha)
{
    if (!(target < current)) return current + releaseAlpha * (target - current);
    return current + engageAlpha * (target - current);
}

inline void applyMonoSideGain(float& left, float& right, float sideGain)
{
    const float mid = 0.5f * (left + right);
    const float side = 0.5f * (left - right) * sideGain;
    left = mid + side;
    right = mid - side;
}

} // namespace dsp
} // namespace stratt
