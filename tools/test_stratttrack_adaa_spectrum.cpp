// Multi-frequency ADAA regression benchmark for the StrattTrack Drive/Circuit stage.
// Coherent FFT records keep leakage out of the comparison. The sample-rate sweep
// uses identical normalized tones at supported rates: the current memoryless
// stage must be rate invariant, while the frequency sweep probes alias folding.
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>
#include "circuit_adaa.h"

static void fft(std::vector<std::complex<double> > &a) {
    const std::size_t n=a.size();
    for(std::size_t i=1,j=0;i<n;++i) {
        std::size_t bit=n>>1;
        for(;j&bit;bit>>=1) j^=bit;
        j^=bit;
        if(i<j) std::swap(a[i],a[j]);
    }
    const double pi=3.14159265358979323846;
    for(std::size_t len=2;len<=n;len<<=1) {
        const double angle=-2.0*pi/static_cast<double>(len);
        const std::complex<double> step(std::cos(angle),std::sin(angle));
        for(std::size_t i=0;i<n;i+=len) {
            std::complex<double> w(1.0,0.0);
            for(std::size_t j=0;j<len/2;++j) {
                const std::complex<double> u=a[i+j],v=a[i+j+len/2]*w;
                a[i+j]=u+v; a[i+j+len/2]=u-v; w*=step;
            }
        }
    }
}

static double nonHarmonicEnergy(const std::vector<std::complex<double> > &s,
                               std::size_t fundamentalBin) {
    const std::size_t nyquist=s.size()/2;
    double energy=0.0;
    for(std::size_t bin=1;bin<nyquist;++bin)
        if(bin%fundamentalBin!=0) energy+=std::norm(s[bin]);
    return energy;
}

static double measure(std::size_t n,std::size_t bin,double amplitude,double drive) {
    const double pi=3.14159265358979323846;
    std::vector<std::complex<double> > naive(n),adaa(n);
    stratt::dsp::CircuitAdaa stage;
    const double last=amplitude*std::sin(2.0*pi*static_cast<double>(bin)*
                                         static_cast<double>(n-1)/static_cast<double>(n));
    stage.process(static_cast<float>(last),static_cast<float>(drive));
    for(std::size_t i=0;i<n;++i) {
        const double x=amplitude*std::sin(2.0*pi*static_cast<double>(bin)*
                                         static_cast<double>(i)/static_cast<double>(n));
        naive[i]=std::complex<double>(stratt::dsp::CircuitAdaa::staticTransfer(x,drive),0.0);
        adaa[i]=std::complex<double>(stage.process(static_cast<float>(x),
                                                    static_cast<float>(drive)),0.0);
    }
    fft(naive); fft(adaa);
    const double raw=nonHarmonicEnergy(naive,bin);
    const double filtered=nonHarmonicEnergy(adaa,bin);
    return filtered/std::max(raw,1.0e-30);
}

int main() {
    const std::size_t n=16384;
    const std::size_t bins[]={89,173,347,683};
    const double rates[]={44100.0,48000.0,96000.0,192000.0};
    const double drives[]={0.55,0.8,1.0};
    for(std::size_t r=0;r<sizeof(rates)/sizeof(rates[0]);++r) {
        for(std::size_t b=0;b<sizeof(bins)/sizeof(bins[0]);++b) {
            for(std::size_t d=0;d<sizeof(drives)/sizeof(drives[0]);++d) {
                const double ratio=measure(n,bins[b],3.0,drives[d]);
                const double frequency=rates[r]*static_cast<double>(bins[b])/static_cast<double>(n);
                std::printf("Fs=%7.0f Hz f=%8.1f Hz drive=%.2f non-harmonic ratio=%.6f (%6.2f dB)\\n",
                            rates[r],frequency,drives[d],ratio,
                            10.0*std::log10(std::max(ratio,1.0e-30)));
                if(!std::isfinite(ratio)) return 1;
                // The original reference case (173 bins, drive 0.8) retains its
                // stricter historical acceptance gate; the expanded matrix has
                // a looser guard to catch gross regressions without overfitting.
                if(bins[b]==173 && drives[d]==0.8 && ratio>=0.35) return 1;
                if(ratio>=0.80) return 2;
            }
        }
    }
    return 0;
}
