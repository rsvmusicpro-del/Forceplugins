// Precision helpers for parallel and matrix summing in the real-time path.
// Products and the final two-term accumulation are evaluated in double precision;
// the plugin's public audio bus remains 32-bit float. Invalid arithmetic is contained
// at the bus boundary, and normalized crossfades cannot extrapolate on bad automation.
#pragma once
#include <cmath>
#include <limits>
namespace stratt { namespace dsp {
inline float finiteFloat(double value) {
 if(!std::isfinite(value)) return 0.0f;
 const double limit=static_cast<double>(std::numeric_limits<float>::max());
 if(value>limit) value=limit;
 if(value< -limit) value=-limit;
 return static_cast<float>(value);
}
inline float finiteInput(float value) {
 return std::isfinite(value)?value:0.0f;
}
inline float sumProducts(float a,float gainA,float b,float gainB) {
 if(!std::isfinite(a)) a=0.0f;
 if(!std::isfinite(gainA)) gainA=0.0f;
 if(!std::isfinite(b)) b=0.0f;
 if(!std::isfinite(gainB)) gainB=0.0f;
 const double result=static_cast<double>(a)*static_cast<double>(gainA)
                    +static_cast<double>(b)*static_cast<double>(gainB);
 return finiteFloat(result);
}
inline float linearBlend(float dry,float wet,float mix) {
 // Crossfades are normalized controls: fail closed on invalid automation and
 // preserve exact endpoint samples (including bit-transparent neutral bypass).
 if(!std::isfinite(mix)) mix=0.0f;
 if(!std::isfinite(dry)) dry=0.0f;
 if(!std::isfinite(wet)) wet=0.0f;
 if(mix<=0.0f) return dry;
 if(mix>=1.0f) return wet;
 const double m=static_cast<double>(mix);
 return finiteFloat(static_cast<double>(dry)*(1.0-m)+static_cast<double>(wet)*m);
}
inline void decodeMidSide(float mid,float side,float &left,float &right) {
 const double m=finiteInput(mid),s=finiteInput(side);
 left=finiteFloat(m+s);
 right=finiteFloat(m-s);
}
inline float monoFoldDown(float left,float right) {
 if(!std::isfinite(left)) left=0.0f;
 if(!std::isfinite(right)) right=0.0f;
 return finiteFloat(0.5*(static_cast<double>(left)+static_cast<double>(right)));
}
// Final host-bus guard: DSP state is already protected locally, but never let
// a malformed/non-finite intermediate escape into the MPC audio output.
inline float finiteAudioOutput(float sample) {
 return std::isfinite(sample) ? sample : 0.0f;
}
}} // namespace stratt::dsp
