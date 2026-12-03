// Runtime regression for selectable Peak/RMS compressor detection.
// SPDX-License-Identifier: MIT
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <cmath>
#include <cstdio>

namespace {
double renderRms(int detectorMode, bool hardPanned, int block)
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
    double sumSquares=0.0;
    int measured=0;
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
                if(!std::isfinite(outputL[i])||!std::isfinite(outputR[i])) return -1.0;
                sumSquares+=static_cast<double>(outputL[i])*outputL[i];
                ++measured;
            }
        }
    }
    return measured>0?std::sqrt(sumSquares/static_cast<double>(measured)):-1.0;
}
}

int main()
{
    for(int block : {32,128,512}) {
        const double peak=renderRms(0,false,block);
        const double rms=renderRms(1,false,block);
        if(!(peak>0.0&&rms>peak*1.10&&std::isfinite(peak)&&std::isfinite(rms))) {
            std::fprintf(stderr,"Peak/RMS detector separation failed at block %d: Peak %.8f RMS %.8f\n",block,peak,rms);
            return 1;
        }
        for(int mode=0;mode<=1;++mode) {
            const double dualMono=renderRms(mode,false,block);
            const double hardPan=renderRms(mode,true,block);
            const double error=std::fabs(dualMono-hardPan);
            if(!(dualMono>0.0&&hardPan>0.0&&error<=1.0e-6*dualMono)) {
                std::fprintf(stderr,"Stereo-link calibration failed: mode %d block %d dual %.8f hard-pan %.8f error %.8g\n",
                             mode,block,dualMono,hardPan,error);
                return 2;
            }
        }
        std::printf("Block %d: Peak %.4f, RMS %.4f; hard-pan calibration OK\n",block,peak,rms);
    }
    std::puts("StrattTrack Peak/RMS detector and stereo-link regressions OK");
    return 0;
}
