#include <cmath>
#include <cstdio>
#include <limits>
#include "sampler_taste.h"
static double rms(const double* x,int n){double s=0;for(int i=0;i<n;++i)s+=x[i]*x[i];return std::sqrt(s/n);}
int main(){
    const double sr=48000.0,pi=3.14159265358979323846;
    stratt::dsp::SamplerTaste bypass;bypass.prepare(static_cast<float>(sr));
    for(int i=0;i<2048;++i){const float x=static_cast<float>(0.7*std::sin(i*.173));if(bypass.process(x,0.0f)!=x)return 1;}
    stratt::dsp::SamplerTaste colour;colour.prepare(static_cast<float>(sr));
    double input[48000]{},output[48000]{};double peak=0;
    for(int i=0;i<48000;++i){const float x=static_cast<float>(0.85*std::sin(2*pi*997*i/sr));input[i]=x;output[i]=colour.process(x,1.0f);if(!std::isfinite(output[i]))return 2;peak=std::fmax(peak,std::fabs(output[i]));}
    if(peak>1.0)return 3;
    const double inRms=rms(input+4096,43904),outRms=rms(output+4096,43904);
    if(!std::isfinite(outRms)||std::fabs(outRms-inRms)<1e-5)return 4;
    stratt::dsp::SamplerTaste left,right,reference;left.prepare(sr);right.prepare(sr);reference.prepare(sr);
    for(int i=0;i<4096;++i){const float x=static_cast<float>(.4*std::sin(i*.071));right.process(static_cast<float>(.3*std::cos(i*.053)),.4f);const float a=left.process(x,.7f);const float b=reference.process(x,.7f);if(a!=b)return 5;}
    if(colour.process(std::numeric_limits<float>::quiet_NaN(),1.0f)!=0.0f)return 6;
    if(!std::isfinite(colour.process(.25f,.8f)))return 7;
    std::puts("Sampler Taste exact bypass, vintage texture, finite recovery and channel isolation OK");return 0;
}
