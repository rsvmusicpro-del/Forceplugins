// Fixed hybrid-triode voicing with a residual-only supply-sag memory.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"
namespace stratt { namespace dsp {
class TubeColour {
public:
    void prepare(float sampleRate) {
        const float sr=std::isfinite(sampleRate)&&sampleRate>=8000.0f?sampleRate:44100.0f;
        sagAttackAlpha_=1.0f-std::exp(-1.0f/(0.018f*sr));
        sagReleaseAlpha_=1.0f-std::exp(-1.0f/(0.180f*sr));
        reset();
    }
    void reset() {
        residualDcInput_=residualDcOutput_=residualLowpass_=supplySag_=0.0f;
    }
    float process(float dry,float nonlinearResidual,float dcPole,float hfAlpha) {
        if(!std::isfinite(dry)) { reset(); return 0.0f; }
        if(!std::isfinite(nonlinearResidual)) { reset(); return dry; }
        dcPole=std::isfinite(dcPole)?std::max(0.0f,std::min(0.9999999f,dcPole)):0.0f;
        hfAlpha=std::isfinite(hfAlpha)?std::max(0.0f,std::min(1.0f,hfAlpha)):1.0f;

        // A compact output-stage supply model: sustained programme level charges
        // a slow reservoir; the generated harmonic residual recovers more slowly
        // than it compresses. The clean programme is deliberately never attenuated.
        const float level=std::min(4.0f,std::fabs(dry));
        const float sagAlpha=level>supplySag_?sagAttackAlpha_:sagReleaseAlpha_;
        supplySag_=flushDenormal(supplySag_+sagAlpha*(level-supplySag_));
        if(!std::isfinite(supplySag_)) supplySag_=0.0f;
        const float residualGain=1.0f/(1.0f+0.25f*supplySag_);
        const float drivenResidual=nonlinearResidual*residualGain;

        const float acResidual=drivenResidual-residualDcInput_+dcPole*residualDcOutput_;
        residualDcInput_=flushDenormal(drivenResidual);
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
    float supplySag_=0.0f,sagAttackAlpha_=0.0f,sagReleaseAlpha_=0.0f;
};
}} // namespace stratt::dsp
