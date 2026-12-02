// Precision helpers for parallel and matrix summing in the real-time path.
// Products and the final two-term accumulation are evaluated in double precision;
// the plugin's public audio bus remains 32-bit float.
#pragma once
#include <cmath>
namespace stratt { namespace dsp {
inline float sumProducts(float a,float gainA,float b,float gainB) {
 return static_cast<float>(static_cast<double>(a)*static_cast<double>(gainA)+static_cast<double>(b)*static_cast<double>(gainB));
}
inline float linearBlend(float dry,float wet,float mix) {
 const double m=mix;
 return static_cast<float>(static_cast<double>(dry)*(1.0-m)+static_cast<double>(wet)*m);
}
inline void decodeMidSide(float mid,float side,float &left,float &right) {
 left=static_cast<float>(static_cast<double>(mid)+static_cast<double>(side));
 right=static_cast<float>(static_cast<double>(mid)-static_cast<double>(side));
}
inline float monoFoldDown(float left,float right) {
 return static_cast<float>(0.5*(static_cast<double>(left)+static_cast<double>(right)));
}
// Final host-bus guard: DSP state is already protected locally, but never let
// a malformed/non-finite intermediate escape into the MPC audio output.
inline float finiteAudioOutput(float sample) {
 return std::isfinite(sample) ? sample : 0.0f;
}
}} // namespace stratt::dsp
