// Velvet colour: shade only the nonlinear residual, never the clean programme.
#pragma once
#include <algorithm>
#include <cmath>
#include "circuit_adaa.h"
#include "dsp_numerics.h"
namespace stratt { namespace dsp {
class VelvetColour {
public:
    void reset() {
        active_=false;
        circuit_.reset();
        residualLowpass_=dcInput_=dcOutput_=previousInput_=0.0f;
        hasPreviousInput_=false;
    }
    float process(float input,float amount,float lowpassAlpha,float dcPole) {
        if(!std::isfinite(input)) { reset(); return 0.0f; }
        amount=std::isfinite(amount)?std::max(0.0f,std::min(1.0f,amount)):0.0f;
        if(amount<=1.0e-6f) {
            // Reset once when leaving the wet path; repeated resets while
            // continuously bypassed do not affect output or future activation.
            if(active_) reset();
            return input;
        }
        active_=true;
        const float bounded=std::max(-64.0f,std::min(64.0f,input));
        // First-order ADAA also averages the identity path between adjacent
        // samples. Subtract that same midpoint, not the current sample, so the
        // residual contains harmonics only and cannot import the ADAA half-sample
        // phase/magnitude response into an otherwise linear programme.
        const float linearReference=hasPreviousInput_?0.5f*(bounded+previousInput_):bounded;
        const float shaped=circuit_.process(bounded,0.28f*amount);
        previousInput_=flushDenormal(bounded);
        hasPreviousInput_=true;
        const float nonlinearResidual=shaped-linearReference;
        // The DC servo and 13.5 kHz pole process harmonics only. Filtering the
        // whole wet signal would alter the clean fundamental even at tiny levels.
        dcPole=std::isfinite(dcPole)?std::max(0.0f,std::min(0.9999999f,dcPole)):0.0f;
        lowpassAlpha=std::isfinite(lowpassAlpha)?std::max(0.0f,std::min(1.0f,lowpassAlpha)):0.0f;
        const float dc=nonlinearResidual-dcInput_+dcPole*dcOutput_;
        dcInput_=flushDenormal(nonlinearResidual);
        dcOutput_=flushDenormal(dc);
        residualLowpass_=flushDenormal(residualLowpass_+lowpassAlpha*(dc-residualLowpass_));
        if(!std::isfinite(residualLowpass_)||!std::isfinite(dcOutput_)) { reset(); return input; }
        const float output=input+residualLowpass_*(0.48f*amount);
        return std::isfinite(output)?output:input;
    }
private:
    CircuitAdaa circuit_;
    float residualLowpass_=0.0f,dcInput_=0.0f,dcOutput_=0.0f,previousInput_=0.0f;
    bool hasPreviousInput_=false;
    bool active_=false;
};
}} // namespace stratt::dsp
