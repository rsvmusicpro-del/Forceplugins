#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>
#include "tape_colour.h"

static void fft(std::vector<std::complex<double> >& a) {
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

static std::vector<double> reference(std::size_t n,int binA,int binB) {
    const int os=8,taps=129,half=taps/2;
    const double pi=3.14159265358979323846,cutoff=0.45/static_cast<double>(os);
    const std::size_t count=n*static_cast<std::size_t>(os);
    std::vector<double> high(count),kernel(taps),out(n);
    for(std::size_t i=0;i<count;++i) {
        const double t=static_cast<double>(i)/count;
        const double x=2.2*std::sin(2*pi*binA*t)+1.6*std::sin(2*pi*binB*t+0.31);
        high[i]=stratt::dsp::TapeColour::staticTransfer(x);
    }
    double sum=0.0;
    for(int k=0;k<taps;++k) {
        const double offset=k-half,arg=2.0*cutoff*offset;
        const double sinc=std::fabs(arg)<1.0e-14?1.0:std::sin(pi*arg)/(pi*arg);
        const double window=0.42+0.5*std::cos(pi*offset/half)+0.08*std::cos(2*pi*offset/half);
        kernel[k]=2.0*cutoff*sinc*window; sum+=kernel[k];
    }
    for(int k=0;k<taps;++k) kernel[k]/=sum;
    for(std::size_t i=0;i<n;++i) {
        const long long centre=static_cast<long long>(i*os)-os/2+half;
        double value=0.0;
        for(int k=0;k<taps;++k) {
            long long index=(centre-k)%static_cast<long long>(count);
            if(index<0) index+=static_cast<long long>(count);
            value+=kernel[k]*high[static_cast<std::size_t>(index)];
        }
        out[i]=value;
    }
    return out;
}

static double error(const std::vector<std::complex<double> >& actual,
                    const std::vector<std::complex<double> >& expected) {
    double e=0.0,energy=0.0;
    for(std::size_t i=0;i<actual.size();++i) {
        const double d=std::abs(actual[i])-std::abs(expected[i]);
        const double r=std::abs(expected[i]);
        const double weight=(i==0||i+1==actual.size())?1.0:2.0;
        e+=weight*d*d; energy+=weight*r*r;
    }
    return e/std::max(energy,1.0e-30);
}

static bool spectralCase(int binA,int binB,double maxRatio) {
    const std::size_t n=4096;
    const double pi=3.14159265358979323846;
    const std::vector<double> ref=reference(n,binA,binB);
    std::vector<std::complex<double> > naive(n),adaa(n),target(n);
    double previous=2.2*std::sin(-2*pi*binA/n)+1.6*std::sin(-2*pi*binB/n+0.31);
    for(std::size_t i=0;i<n;++i) {
        const double t=static_cast<double>(i)/n;
        const double x=2.2*std::sin(2*pi*binA*t)+1.6*std::sin(2*pi*binB*t+0.31);
        naive[i]={stratt::dsp::TapeColour::staticTransfer(x),0.0};
        adaa[i]={stratt::dsp::TapeColour::staticAdaa(x,previous),0.0};
        target[i]={ref[i],0.0};
        previous=x;
    }
    fft(naive); fft(adaa); fft(target);
    const double naiveError=error(naive,target), adaaError=error(adaa,target);
    const double ratio=adaaError/std::max(naiveError,1.0e-30);
    std::printf("Tape | %5.0f + %5.0f Hz | naive %.6g | ADAA %.6g | ratio %.3f\n",
        48000.0*binA/n,48000.0*binB/n,naiveError,adaaError,ratio);
    return std::isfinite(ratio)&&ratio<maxRatio;
}

int main() {
    const double pi=3.14159265358979323846;
    const int count=96000;
    double inputEnergy=0.0,outputEnergy=0.0;
    stratt::dsp::TapeColour bypass;
    bypass.prepare(48000.0f);
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(0.7*std::sin(2*pi*997.0*i/48000.0));
        if(bypass.process(x,0.0f)!=x) return 1;
    }

    stratt::dsp::TapeColour tape;
    tape.prepare(48000.0f);
    for(int i=0;i<count;++i) {
        const float x=static_cast<float>(0.7*std::sin(2*pi*997.0*i/48000.0));
        const float y=tape.process(x,1.0f);
        if(!std::isfinite(y)||std::fabs(y)>1.0f) return 2;
        inputEnergy+=static_cast<double>(x)*x;
        outputEnergy+=static_cast<double>(y)*y;
    }
    const double inputRms=std::sqrt(inputEnergy/count),outputRms=std::sqrt(outputEnergy/count);
    if(!(outputRms>0.05&&outputRms<inputRms*0.75)) return 3;

    // The head-loss and head-bump poles must land on their requested
    // digital -3 dB corners, rather than the shifted analog-exp approximation.
    for(double sr: {44100.0,48000.0,96000.0,192000.0}) {
        for(double cutoff: {110.0,15500.0}) {
            const float alpha=stratt::dsp::TapeColour::lowpassAlpha(
                static_cast<float>(sr),static_cast<float>(cutoff));
            if(cutoff>=0.49*sr) {
                if(alpha!=1.0f) return 11;
                continue;
            }
            const double w=2.0*pi*cutoff/sr;
            const double denominator=std::sqrt(
                1.0+std::pow(1.0-static_cast<double>(alpha),2.0)
                -2.0*(1.0-static_cast<double>(alpha))*std::cos(w));
            const double magnitude=static_cast<double>(alpha)/denominator;
            if(std::fabs(20.0*std::log10(magnitude)+3.01029995664)>2.0e-5)
                return 12;
        }
    }
    if(stratt::dsp::TapeColour::lowpassAlpha(8000.0f,15500.0f)!=1.0f)
        return 13;

    const double rates[]={8000.0,44100.0,48000.0,96000.0,192000.0};
    for(double sr:rates) {
        stratt::dsp::TapeColour instance;
        instance.prepare(static_cast<float>(sr));
        for(int i=0;i<static_cast<int>(sr*0.1);++i) {
            const float x=0.8f*std::sin(static_cast<float>(2*pi*997.0*i/sr));
            const float y=instance.process(x,0.85f);
            if(!std::isfinite(y)||std::fabs(y)>1.0f) return 4;
        }
    }

    stratt::dsp::TapeColour history,fresh;
    history.prepare(48000.0f); fresh.prepare(48000.0f);
    for(int i=0;i<4096;++i) history.process(0.65f,0.9f);
    const float conditioned=history.process(0.12f,0.9f);
    const float unconditioned=fresh.process(0.12f,0.9f);
    if(std::fabs(conditioned-unconditioned)<1.0e-5f) return 5;
    history.reset(); fresh.reset();
    if(history.process(0.12f,0.9f)!=fresh.process(0.12f,0.9f)) return 6;

    // Active -> bypass clears the magnetic/head history once; repeated bypass
    // samples must remain transparent and reactivation must match a fresh unit.
    stratt::dsp::TapeColour reengaged,referenceUnit;
    reengaged.prepare(48000.0f); referenceUnit.prepare(48000.0f);
    for(int i=0;i<4096;++i) reengaged.process(0.6f,0.9f);
    for(int i=0;i<2048;++i) {
        const float dry=0.2f*std::sin(0.11f*i);
        if(reengaged.process(dry,0.0f)!=dry) return 14;
    }
    if(reengaged.process(0.12f,0.9f)!=referenceUnit.process(0.12f,0.9f)) return 15;

    stratt::dsp::TapeColour subnormal,clean;
    subnormal.prepare(48000.0f); clean.prepare(48000.0f);
    if(subnormal.process(1.0e-40f,0.9f)!=0.0f) return 7;
    if(subnormal.process(0.1f,0.9f)!=clean.process(0.1f,0.9f)) return 8;
    if(!spectralCase(1001,1301,0.75)) return 9;
    if(!spectralCase(701,997,0.75)) return 10;
    std::printf("StrattTrack Tape ADAA, transparent bypass, memory reset and sample-rate stability OK (RMS %.4f -> %.4f)\n",inputRms,outputRms);
    return 0;
}
