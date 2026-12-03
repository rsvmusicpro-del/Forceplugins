// Runtime regression for selectable Peak/RMS compressor detection.
// SPDX-License-Identifier: MIT
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <cmath>
#include <initializer_list>
#include <cstdio>

namespace {
struct RenderResult {
    double left;
    double right;
    bool finite;
};

RenderResult renderRms(int detectorMode, bool hardPanned, int block)
{
    StrattTrack plugin;
    plugin.set(kOutput,0.0f);
    plugin.set(kPreamp,0.0f);
    plugin.set(kGateThresh,-80.0f);
    plugin.set(kGateRange,60.0f);
    plugin.set(kCompThresh,-12.0f);
    plugin.set(kCompRatio,4.0f);
    plugin.set(kCompAttack,0.1f);
    plugin.set(kCompRelease,100.0f);
    plugin.set(kCompMakeup,0.0f);
    plugin.set(kCompDetector,static_cast<float>(detectorMode));
    plugin.set(kDrive,0.0f);
    plugin.set(kCircuitMix,0.0f);
    plugin.prepare(48000.0,block);

    constexpr int totalFrames=48000;
    float inputL[512],inputR[512],outputL[512],outputR[512];
    const float* inputs[2]={inputL,inputR};
    float* outputs[2]={outputL,outputR};
    double phase=0.0;
    const double phaseStep=6.28318530717958647692*997.0/48000.0;
    double sumL=0.0,sumR=0.0;
    int measured=0;
    bool finite=true;
    for(int offset=0;offset<totalFrames;offset+=block) {
        const int frames=block<totalFrames-offset?block:totalFrames-offset;
        for(int i=0;i<frames;++i) {
            const float sample=0.5f*static_cast<float>(std::sin(phase));
            inputL[i]=sample;
            inputR[i]=hardPanned?0.0f:sample;
            phase+=phaseStep;
            if(phase>=6.28318530717958647692) phase-=6.28318530717958647692;
        }
        mpc::ProcessContext context;
        context.inputs=inputs;
        context.outputs=outputs;
        context.numInputs=2;
        context.numOutputs=2;
        context.numFrames=frames;
        context.sampleRate=48000.0;
        plugin.process(context);
        if(offset>=24000) {
            for(int i=0;i<frames;++i) {
                if(!std::isfinite(outputL[i])||!std::isfinite(outputR[i])) finite=false;
                sumL+=static_cast<double>(outputL[i])*outputL[i];
                sumR+=static_cast<double>(outputR[i])*outputR[i];
                ++measured;
            }
        }
    }
    const double divisor=measured>0?static_cast<double>(measured):1.0;
    return {std::sqrt(sumL/divisor),std::sqrt(sumR/divisor),finite};
}
}

int main()
{
    double peakReference=0.0,rmsReference=0.0;
    for(int block : {32,128,512}) {
        const RenderResult peak=renderRms(0,false,block);
        const RenderResult rms=renderRms(1,false,block);
        if(!(peak.finite&&rms.finite&&peak.left>0.0&&rms.left>peak.left*1.10)) {
            std::fprintf(stderr,"Peak/RMS detector separation failed at block %d: Peak %.8f RMS %.8f\n",
                         block,peak.left,rms.left);
            return 1;
        }
        if(std::fabs(peak.left-peak.right)>1.0e-6*peak.left ||
           std::fabs(rms.left-rms.right)>1.0e-6*rms.left) {
            std::fprintf(stderr,"Dual-mono image mismatch at block %d\n",block);
            return 2;
        }
        if(block==32) { peakReference=peak.left; rmsReference=rms.left; }
        else if(std::fabs(peak.left-peakReference)>0.005*peakReference ||
                std::fabs(rms.left-rmsReference)>0.005*rmsReference) {
            std::fprintf(stderr,"Block-size response drift at block %d\n",block);
            return 3;
        }
        const RenderResult hardPanPeak=renderRms(0,true,block);
        const RenderResult hardPanRms=renderRms(1,true,block);
        if(!(hardPanPeak.finite&&hardPanRms.finite&&hardPanPeak.left>0.0&&hardPanRms.left>0.0)) {
            std::fprintf(stderr,"Hard-panned detector produced invalid output at block %d\n",block);
            return 4;
        }
        std::printf("Block %d: Peak %.4f, RMS %.4f; dual-mono and hard-pan finite\n",
                    block,peak.left,rms.left);
    }
    std::puts("StrattTrack Peak/RMS detector, block-size and stereo regressions OK");
    return 0;
}
