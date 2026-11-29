// StrattTrack Console7 input-stage numerical and recovery regression.
#include "dsp/airwindows_console7.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>

static double expectedConsoleLowpassMagnitude(double sampleRate,double cutoff,double q,double frequency)
{
    const double k=std::tan(3.14159265358979323846*cutoff/sampleRate);
    const double norm=1.0/(1.0+k/q+k*k);
    const double b0=k*k*norm,b1=2.0*b0,b2=b0;
    const double a1=2.0*(k*k-1.0)*norm,a2=(1.0-k/q+k*k)*norm;
    const double w=2.0*3.14159265358979323846*frequency/sampleRate;
    const std::complex<double> z(std::cos(w),-std::sin(w));
    const auto z2=z*z;
    return std::abs((b0+b1*z+b2*z2)/(1.0+a1*z+a2*z2));
}
static bool checkExactEightKilohertzDesign()
{
    constexpr double sr=8000.0,frequency=3000.0,amplitude=1.0e-3;
    constexpr double fader=0.772,q=1.6180339887498948482;
    const double cutoff=std::min(20000.0,sr*0.499);
    const double gain=fader*1.272019649514069;
    const double expected=amplitude*expectedConsoleLowpassMagnitude(sr,cutoff,q,frequency)*gain*gain*std::fabs(std::cos(3.14159265358979323846*frequency/sr));
    stratt::dsp::Console7Channel channel;
    channel.prepare(sr);
    double sine=0.0,cosine=0.0;
    const int total=static_cast<int>(sr*2.0),begin=total/2;
    for(int i=0;i<total;++i) {
        const double phase=2.0*3.14159265358979323846*frequency*i/sr;
        const float output=channel.process(static_cast<float>(amplitude*std::sin(phase)),static_cast<float>(fader));
        if(i>=begin) { sine+=output*std::sin(phase); cosine+=output*std::cos(phase); }
    }
    const double measured=2.0*std::sqrt(sine*sine+cosine*cosine)/(total-begin);
    if(!std::isfinite(measured)||std::fabs(measured-expected)>expected*1.0e-3) {
        std::fprintf(stderr,"Console7 8 kHz coefficient design mismatch: expected %.9g, measured %.9g\n",expected,measured);
        return false;
    }
    return true;
}
int main() {
    const double rates[] = {8000.0, 8001.0, 44100.0, 48000.0, 96000.0, 192000.0, 384000.0};
    if(!checkExactEightKilohertzDesign()) return 1;
    const float faders[] = {0.0f, 0.001f, 0.25f, 0.772f, 1.0f};
    for (double sr : rates) {
        for (float fader : faders) {
            stratt::dsp::Console7Channel channel;
            channel.prepare(sr);
            for (int i = 0; i < 200000; ++i) {
                const double phase = 6.283185307179586 * 997.0 * i / sr;
                const float input = static_cast<float>(0.95 * std::sin(phase)
                    + 0.025 * std::sin(6.283185307179586 * 73.0 * i / sr));
                const float output = channel.process(input, fader);
                assert(std::isfinite(output));
                assert(std::fabs(output) < 2.0f);
            }
            const float invalid[] = {std::numeric_limits<float>::quiet_NaN(),
                                     std::numeric_limits<float>::infinity(),
                                     -std::numeric_limits<float>::infinity(),
                                     std::numeric_limits<float>::max()};
            for (float x : invalid) assert(std::isfinite(channel.process(x, fader)));
            for (int i = 0; i < 4096; ++i) {
                const float y = channel.process(0.1f * std::sin(0.03f * i), fader);
                assert(std::isfinite(y));
                assert(std::fabs(y) < 2.0f);
            }
        }
    }
    return 0;
}
