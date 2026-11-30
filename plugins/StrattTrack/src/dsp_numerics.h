// SPDX-License-Identifier: MIT
// Tiny realtime-safe numerical helper shared by StrattTrack DSP and its tests.
#ifndef STRATTTRACK_DSP_NUMERICS_H
#define STRATTTRACK_DSP_NUMERICS_H
namespace stratt {
namespace dsp {
inline float flushDenormal(float value)
{
    return (value > -1.0e-30f && value < 1.0e-30f) ? 0.0f : value;
}
} // namespace dsp
} // namespace stratt
#endif
