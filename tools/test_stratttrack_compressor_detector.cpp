// Runtime regression for selectable Peak/RMS compressor detection.
// SPDX-License-Identifier: MIT
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
double renderRms(int detectorMode)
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
    plugin.prepare(48000.0,128);

    constexpr int block=128;
    constexpr int totalFrames=48000;
    float inputL[block],inputR[block],outputL[block],outputR[block];
    const float* inputs[2]={inputL,inputR};
    float* outputs[2]={outputL,outputR};
    double phase=0.0;
    const double phaseStep=6.28318530717958647692*997.0/48000.0;
    double sumSquares=0.0;
    int measured=0;
    for(int offset=0;offset<totalFrames;offset+=block) {
        for(int i=0;i<block;++i) {
            const float sample=0.5f*static_cast<float>(std::sin(phase));
            inputL[i]=inputR[i]=sample;
            phase+=phaseStep;
            if(phase>=6.28318530717958647692) phase-=6.28318530717958647692;
        }
        mpc::ProcessContext context;
        context.inputs=inputs;
        context.outputs=outputs;
        context.numInputs=2;
        context.numOutputs=2;
        context.numFrames=block;
        context.sampleRate=48000.0;
        plugin.process(context);
        if(offset>=24000) {
            for(int i=0;i<block;++i) {
                if(!std::isfinite(outputL[i])||!std::isfinite(outputR[i])) return -1.0;
                sumSquares+=0.5*(static_cast<double>(outputL[i])*outputL[i]+
                                 static_cast<double>(outputR[i])*outputR[i]);
                ++measured;
            }
        }
    }
    return std::sqrt(sumSquares/static_cast<double>(measured));
}
}

int main()
{
    const double peak=renderRms(0);
    const double rms=renderRms(1);
    if(!(peak>0.0&&rms>peak*1.10&&std::isfinite(peak)&&std::isfinite(rms))) {
        std::fprintf(stderr,"Peak/RMS compressor detector mismatch: peak %.8f RMS %.8f\n",peak,rms);
        return 1;
    }
    std::printf("StrattTrack Peak/RMS detector separation OK: Peak %.4f, RMS %.4f\n",peak,rms);
    return 0;
}
