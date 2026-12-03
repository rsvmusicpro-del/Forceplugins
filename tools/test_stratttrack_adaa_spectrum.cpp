// Multi-frequency ADAA regression benchmark for the StrattTrack Drive/Circuit stage.
// Coherent FFT records keep leakage out of the comparison. Frequencies are held
// approximately constant while sample rate changes, probing rate-dependent folding.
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
    const double rates[]={44100.0,48000.0,96000.0,192000.0};
    const double frequencies[]={465.9,1000.0,3000.0,6000.0,9000.0};
    const double drives[]={0.55,0.8,1.0};
    for(std::size_t r=0;r<sizeof(rates)/sizeof(rates[0]);++r) {
        for(std::size_t f=0;f<sizeof(frequencies)/sizeof(frequencies[0]);++f) {
            const std::size_t bin=static_cast<std::size_t>(
                std::floor(frequencies[f]*static_cast<double>(n)/rates[r]+0.5));
            if(bin==0 || bin>=n/2) continue;
            const double actualFrequency=rates[r]*static_cast<double>(bin)/static_cast<double>(n);
            for(std::size_t d=0;d<sizeof(drives)/sizeof(drives[0]);++d) {
                const double ratio=measure(n,bin,3.0,drives[d]);
                std::printf("Fs=%7.0f Hz f=%8.1f Hz drive=%.2f non-harmonic ratio=%.6f (%6.2f dB)\n",
                            rates[r],actualFrequency,drives[d],ratio,
                            10.0*std::log10(std::max(ratio,1.0e-30)));
                if(!std::isfinite(ratio)) return 1;
                // Preserve the original coherent reference case and acceptance gate.
                if(r==0 && bin==173 && drives[d]==0.8 && ratio>=0.35) return 1;
                if(ratio>=0.80) return 2;
            }
        }
    }
    return 0;
}
