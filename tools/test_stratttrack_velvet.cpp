#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "velvet_colour.h"
static double rms(const double* x,int n){double s=0;for(int i=0;i<n;++i)s+=x[i]*x[i];return std::sqrt(s/n);}
int main(){
    const double sr=48000.0,pi=3.14159265358979323846;
    const float alpha=static_cast<float>(1.0-std::exp(-2*pi*13500.0/sr));
    const float pole=static_cast<float>(std::exp(-2*pi*3.0/sr));
    stratt::dsp::VelvetColour bypass;
    for(int i=0;i<512;++i){float x=static_cast<float>(std::sin(i*.173)*.7);if(bypass.process(x,0,alpha,pole)!=x)return 1;}
    // Infinitesimal programme level must retain unity gain: the colour is residual-only.
    stratt::dsp::VelvetColour quiet; double in[8192]{},out[8192]{};
    for(int i=0;i<8192;++i){float x=static_cast<float>(1e-4*std::sin(2*pi*997*i/sr));in[i]=x;out[i]=quiet.process(x,1,alpha,pole);}
    double ratio=rms(out+1024,7168)/rms(in+1024,7168);
    if(!std::isfinite(ratio)||std::fabs(ratio-1)>2e-5){std::fprintf(stderr,"quiet gain %.12g\n",ratio);return 2;}
    // At programme level, the asymmetric transfer must create measurable H2 without clipping.
    stratt::dsp::VelvetColour colour;double re=0,im=0,peak=0;const int n=48000;
    for(int i=0;i<n;++i){float x=static_cast<float>(.7*std::sin(2*pi*997*i/sr));float y=colour.process(x,1,alpha,pole);if(!std::isfinite(y))return 3;peak=std::max(peak,std::fabs((double)y));if(i>4800){double p=2*pi*1994*i/sr;re+=y*std::cos(p);im-=y*std::sin(p);}}
    double h2=2*std::hypot(re,im)/(n-4800);if(h2<1e-4||peak>1)return 4;
    // One instance's stereo partner cannot alter its recursive history.
    stratt::dsp::VelvetColour left,right,reference;
    for(int i=0;i<4096;++i){float x=static_cast<float>(.4*std::sin(i*.071)),y=static_cast<float>(.3*std::cos(i*.053));float a=left.process(x,.7f,alpha,pole);right.process(y,.4f,alpha,pole);if(a!=reference.process(x,.7f,alpha,pole))return 5;}
    // Repeated dry bypass is transparent; reactivation starts from cleared ADAA
    // and residual-filter memories, exactly like a newly prepared instance.
    stratt::dsp::VelvetColour reengaged,fresh;
    for(int i=0;i<4096;++i) reengaged.process(static_cast<float>(.55*std::sin(i*.037)),.8f,alpha,pole);
    for(int i=0;i<2048;++i) {
        const float dry=static_cast<float>(.25*std::cos(i*.09));
        if(reengaged.process(dry,0.0f,alpha,pole)!=dry)return 8;
    }
    const float first=reengaged.process(.12f,.8f,alpha,pole);
    const float cleanStart=fresh.process(.12f,.8f,alpha,pole);
    if(first!=cleanStart)return 9;
    if(colour.process(std::numeric_limits<float>::quiet_NaN(),1,alpha,pole)!=0)return 6;
    if(!std::isfinite(colour.process(.25f,.8f,alpha,pole)))return 7;
    std::puts("Velvet residual-only colour, clean-path invariance, harmonic generation and state isolation OK");return 0;
}
