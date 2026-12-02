// Fixed hybrid-triode voicing: nonlinear residual only, channel-local state.
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"
namespace stratt { namespace dsp {
class TubeColour {
public:
    void reset() { residualDcInput_=residualDcOutput_=residualLowpass_=0.0f; }
    float process(float dry,float nonlinearResidual,float dcPole,float hfAlpha) {
        if(!std::isfinite(dry)) { reset(); return 0.0f; }
        if(!std::isfinite(nonlinearResidual)) { reset(); return dry; }
        dcPole=std::isfinite(dcPole)?std::max(0.0f,std::min(0.9999999f,dcPole)):0.0f;
        hfAlpha=std::isfinite(hfAlpha)?std::max(0.0f,std::min(1.0f,hfAlpha)):1.0f;
        const float acResidual=nonlinearResidual-residualDcInput_+dcPole*residualDcOutput_;
        residualDcInput_=flushDenormal(nonlinearResidual);
        residualDcOutput_=flushDenormal(acResidual);
        residualLowpass_=flushDenormal(residualLowpass_+hfAlpha*(acResidual-residualLowpass_));
        const float output=dry+0.72f*residualLowpass_+0.28f*acResidual;
        if(!std::isfinite(output)||!std::isfinite(residualLowpass_)||!std::isfinite(residualDcOutput_)) {
            reset(); return dry;
        }
        return flushDenormal(output);
    }
private:
    float residualDcInput_=0.0f,residualDcOutput_=0.0f,residualLowpass_=0.0f;
};
}} // namespace stratt::dsp
