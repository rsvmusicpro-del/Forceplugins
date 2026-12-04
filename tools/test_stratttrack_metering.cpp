#include <algorithm>
#include <cmath>
#include <cstdio>
#include "stratttrack_metering.h"

int main() {
    const double pi=3.14159265358979323846;
    const int n=48000*3;
    stratt::dsp::TruePeakMeter peak;
    double samplePeak=0.0,referencePeak=0.0;
    const double f1=0.431,f2=0.473;
    for(int i=0;i<n;++i) {
        const double phase=2.0*pi*i;
        const float x=static_cast<float>(0.46*std::sin(phase*f1+0.23)+0.39*std::sin(phase*f2+1.17));
        samplePeak=std::max(samplePeak,std::fabs(static_cast<double>(x)));
        peak.process(x,0.0f);
    }
    for(int i=0;i<n*32;++i) {
        const double t=static_cast<double>(i)/32.0;
        const double x=0.46*std::sin(2.0*pi*t*f1+0.23)+0.39*std::sin(2.0*pi*t*f2+1.17);
        referencePeak=std::max(referencePeak,std::fabs(x));
    }
    const double measured=peak.takePeak();
    const double errorDb=std::fabs(20.0*std::log10(measured/referencePeak));
    if(!(measured>samplePeak&&errorDb<0.15)) {
        std::fprintf(stderr,"true peak sample %.6f measured %.6f reference %.6f error %.4f dB\n",
                     samplePeak,measured,referencePeak,errorDb);
        return 1;
    }

    stratt::dsp::LoudnessMeter loudness;
    loudness.prepare(48000.0f);
    for(int i=0;i<48000*4;++i) {
        const float x=static_cast<float>(0.1*std::sin(2.0*pi*1000.0*i/48000.0));
        loudness.process(x,x);
    }
    const double integrated=loudness.integratedLufs();
    if(!std::isfinite(integrated)||std::fabs(integrated+20.7)>1.0) {
        std::fprintf(stderr,"integrated LUFS %.3f (expected about -20.7)\n",integrated);
        return 2;
    }
    const double shortTerm=loudness.shortTermLufs();
    if(!std::isfinite(shortTerm)||std::fabs(shortTerm-integrated)>0.2) return 3;

    loudness.reset();
    for(int i=0;i<48000;++i) loudness.process(0.0f,0.0f);
    if(loudness.integratedLufs()!=-120.0f) return 4;
    peak.reset();
    if(peak.consumeReset()!=true||peak.takePeak()!=0.0f) return 5;
    std::puts("True-peak 4x interpolation and BS.1770 K-weighted integrated loudness OK");
    return 0;
}
