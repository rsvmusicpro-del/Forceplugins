// SPDX-License-Identifier: MIT
// Shared realtime-safe numerical helpers. Values below the audio floor are
// flushed only after the caller has checked for non-finite input/state.
#ifndef MPC_DSP_NUMERICS_H
#define MPC_DSP_NUMERICS_H
namespace mpc { namespace dsp {
inline float flushDenormal(float value)
{
    return (value > -1.0e-30f && value < 1.0e-30f) ? 0.0f : value;
}
inline double flushDenormal(double value)
{
    return (value > -1.0e-30 && value < 1.0e-30) ? 0.0 : value;
}
}} // namespace mpc::dsp
#endif
