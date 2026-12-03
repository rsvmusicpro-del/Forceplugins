#include <cmath>
#include <cstdio>
#include <limits>
#include "tape_colour.h"

static double rms(const double* values, int count) {
    double sum=0.0;
    for(int i=0;i<count;++i) sum+=values[i]*values[i];
    return std::sqrt(sum/static_cast<double>(count));
}

int main() {
    const double pi=3.14159265358979323846;
    const int count=96000;
    double dry[count],wet[count];

    stratt::dsp::TapeColour bypass;
    bypass.prepare(48000.0f);
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(0.7*std::sin(2.0*pi*997.0*i/48000.0));
        if(bypass.process(x,0.0f)!=x) return 1;
    }

    stratt::dsp::TapeColour tape;
    tape.prepare(48000.0f);
    for(int i=0;i<count;++i) {
        dry[i]=0.7*std::sin(2.0*pi*997.0*i/48000.0);
        wet[i]=tape.process(static_cast<float>(dry[i]),1.0f);
        if(!std::isfinite(wet[i]) || std::fabs(wet[i])>1.0) return 2;
    }
    const double inputRms=rms(dry,count);
    const double outputRms=rms(wet,count);
    if(!(outputRms>0.05 && outputRms<inputRms*0.75)) return 3;

    stratt::dsp::TapeColour medium;
    medium.prepare(44100.0f);
    double mediumError=0.0;
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(0.3*std::sin(2.0*pi*440.0*i/44100.0));
        const float y=medium.process(x,0.5f);
        if(!std::isfinite(y) || std::fabs(y)>1.0f) return 4;
        const double delta=static_cast<double>(y)-x;
        mediumError+=delta*delta;
    }
    if(std::sqrt(mediumError/count)<0.002) return 5;

    // History changes the magnetic-memory response; reset must remove it.
    stratt::dsp::TapeColour conditioned, fresh;
    conditioned.prepare(48000.0f);
    fresh.prepare(48000.0f);
    for(int i=0;i<4096;++i) conditioned.process(0.65f,0.9f);
    const float withHistory=conditioned.process(0.12f,0.9f);
    const float withoutHistory=fresh.process(0.12f,0.9f);
    if(!std::isfinite(withHistory) || !std::isfinite(withoutHistory)) return 6;
    if(std::fabs(withHistory-withoutHistory)<1.0e-5f) return 7;
    conditioned.reset();
    fresh.reset();
    if(conditioned.process(0.12f,0.9f)!=fresh.process(0.12f,0.9f)) return 8;

    const float rates[]={8000.0f,44100.0f,48000.0f,96000.0f,192000.0f};
    for(float sr:rates) {
        stratt::dsp::TapeColour instance;
        instance.prepare(sr);
        for(int i=0;i<static_cast<int>(sr*0.1f);++i) {
            const float x=0.8f*std::sin(static_cast<float>(2.0*pi*997.0*i/sr));
            const float y=instance.process(x,0.85f);
            if(!std::isfinite(y) || std::fabs(y)>1.0f) return 9;
        }
    }

    if(tape.process(std::numeric_limits<float>::quiet_NaN(),0.8f)!=0.0f) return 10;
    if(!std::isfinite(tape.process(0.2f,0.8f))) return 11;

    // Subnormal programme values must not leave denormal recursive state in
    // the magnetic-memory, playback-head or head-bump paths (ARM64 CPU guard).
    stratt::dsp::TapeColour subnormal, clean;
    subnormal.prepare(48000.0f);
    clean.prepare(48000.0f);
    if(subnormal.process(1.0e-40f,0.9f)!=0.0f) return 12;
    if(subnormal.process(0.1f,0.9f)!=clean.process(0.1f,0.9f)) return 13;
    std::printf("StrattTrack Tape: transparent bypass, soft compression, memory reset and sample-rate stability OK (RMS %.4f -> %.4f)\n",inputRms,outputRms);
    return 0;
}
