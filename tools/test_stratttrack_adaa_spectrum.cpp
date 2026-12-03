#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>
#include "circuit_adaa.h"

static void fft(std::vector<std::complex<double> > &a){
    const std::size_t n=a.size();
    for(std::size_t i=1,j=0;i<n;++i){
        std::size_t bit=n>>1;
        for(;j&bit;bit>>=1) j^=bit;
        j^=bit;
        if(i<j) std::swap(a[i],a[j]);
    }
    const double pi=3.14159265358979323846;
    for(std::size_t len=2;len<=n;len<<=1){
        const double angle=-2.0*pi/static_cast<double>(len);
        const std::complex<double> step(std::cos(angle),std::sin(angle));
        for(std::size_t i=0;i<n;i+=len){
            std::complex<double> w(1.0,0.0);
            for(std::size_t j=0;j<len/2;++j){
                const std::complex<double> u=a[i+j],v=a[i+j+len/2]*w;
                a[i+j]=u+v;
                a[i+j+len/2]=u-v;
                w*=step;
            }
        }
    }
}

static double nonHarmonicEnergy(const std::vector<std::complex<double> > &s,
                                std::size_t fundamentalBin){
    const std::size_t nyquist=s.size()/2;
    double energy=0.0;
    for(std::size_t bin=1;bin<nyquist;++bin){
        if(bin%fundamentalBin!=0) energy+=std::norm(s[bin]);
    }
    return energy;
}

int main(){
    const std::size_t n=16384, fundamentalBin=173;
    const double pi=3.14159265358979323846, amplitude=3.0, drive=0.8;
    std::vector<std::complex<double> > naive(n),adaa(n);
    stratt::dsp::CircuitAdaa stage;
    const double last=amplitude*std::sin(2.0*pi*fundamentalBin*
                       static_cast<double>(n-1)/static_cast<double>(n));
    stage.process(static_cast<float>(last),static_cast<float>(drive));
    for(std::size_t i=0;i<n;++i){
        const double x=amplitude*std::sin(2.0*pi*fundamentalBin*
                          static_cast<double>(i)/static_cast<double>(n));
        naive[i]=std::complex<double>(
            stratt::dsp::CircuitAdaa::staticTransfer(x,drive),0.0);
        adaa[i]=std::complex<double>(stage.process(static_cast<float>(x),
                                                   static_cast<float>(drive)),0.0);
    }
    fft(naive);
    fft(adaa);
    const double raw=nonHarmonicEnergy(naive,fundamentalBin);
    const double filtered=nonHarmonicEnergy(adaa,fundamentalBin);
    const double ratio=filtered/std::max(raw,1.0e-30);
    std::printf("ADAA non-harmonic spectral energy ratio: %.6f (%.2f dB)\n",
                ratio,10.0*std::log10(std::max(ratio,1.0e-30)));
    // A coherent single-tone test isolates folded nonlinear harmonics. The
    // first-order ADAA interval average must reduce this energy materially.
    if(!std::isfinite(ratio)||ratio>=0.35) return 1;
    return 0;
}
