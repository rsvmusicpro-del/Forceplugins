#include <algorithm>
#include <cmath>
#include <cstdio>
#include "stratttrack_metering.h"

int main() {
    const double pi=3.14159265358979323846;
    const int n=48000*3;
    stratt::dsp::TruePeakMeter peak;
    double samplePeak=0.0,referencePeak=0.0;
    const double frequency=0.4;
    for(int i=0;i<n;++i) {
        const double phase=2.0*pi*i;
        const float x=static_cast<float>(0.9*std::sin(phase*frequency));
        samplePeak=std::max(samplePeak,std::fabs(static_cast<double>(x)));
        peak.process(x,0.0f);
    }
    for(int i=0;i<n*32;++i) {
        const double t=static_cast<double>(i)/32.0;
        const double x=0.9*std::sin(2.0*pi*t*frequency);
        referencePeak=std::max(referencePeak,std::fabs(x));
    }
    const double measured=peak.takePeak();
    const double errorDb=std::fabs(20.0*std::log10(measured/referencePeak));
    if(!(measured>samplePeak&&errorDb<0.15)) {
        std::fprintf(stderr,"true peak sample %.6f measured %.6f reference %.6f error %.4f dB\n",
                     samplePeak,measured,referencePeak,errorDb);
        return 1;
    }

    const double rates[]={44100.0,48000.0,96000.0,192000.0};
    for(double sr:rates) {
        stratt::dsp::LoudnessMeter loudness;
        loudness.prepare(static_cast<float>(sr));
        const int samples=static_cast<int>(sr*4.0);
        for(int i=0;i<samples;++i) {
            const float x=static_cast<float>(0.1*std::sin(2.0*pi*997.0*i/sr));
            loudness.process(x,x);
        }
        loudness.update();
        const double integrated=loudness.integratedLufs();
        if(!std::isfinite(integrated)||std::fabs(integrated+20.0)>0.1) {
            std::fprintf(stderr,"integrated LUFS %.3f at %.0f Hz (expected about -20)\n",integrated,sr);
            return 2;
        }
        const double shortTerm=loudness.shortTermLufs();
        if(!std::isfinite(shortTerm)||std::fabs(shortTerm-integrated)>0.2) return 3;
        loudness.reset();
        for(int i=0;i<static_cast<int>(sr);++i) loudness.process(0.0f,0.0f);
        loudness.update();
        if(loudness.integratedLufs()!=-120.0f) return 4;
    }
    peak.reset();
    if(peak.consumeReset()!=true||peak.takePeak()!=0.0f) return 5;
    std::puts("True-peak 4x interpolation and BS.1770 K-weighted integrated loudness OK");
    return 0;
}
