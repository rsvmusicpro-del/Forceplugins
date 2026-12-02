#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "tube_colour.h"
int main(){
 const double pi=3.14159265358979323846,sr=48000.0;
 const float pole=static_cast<float>(std::exp(-2*pi*3.0/sr));
 const float alpha=static_cast<float>(1.0-std::exp(-2*pi*18000.0/sr));
 stratt::dsp::TubeColour transparent;
 for(int i=0;i<4096;++i){float x=static_cast<float>(.7*std::sin(2*pi*997*i/sr));if(transparent.process(x,0,pole,alpha)!=x)return 1;}
 stratt::dsp::TubeColour dc;
 for(int i=0;i<8192;++i){float x=.125f;if(std::fabs(dc.process(x,0,pole,alpha)-x)>1e-7f)return 2;}
 stratt::dsp::TubeColour servo; double mean=0; const int n=static_cast<int>(sr*3);
 for(int i=0;i<n;++i){float y=servo.process(0.0f,0.02f,pole,alpha);if(!std::isfinite(y))return 3;if(i>sr*2)mean+=y;}
 mean/=sr;if(std::fabs(mean)>2e-5)return 4;
 stratt::dsp::TubeColour peak;double maxPeak=0;
 for(int i=0;i<48000;++i){float x=static_cast<float>(.95*std::sin(2*pi*997*i/sr));float r=static_cast<float>(.12*std::sin(2*pi*1994*i/sr));float y=peak.process(x,r,pole,alpha);if(!std::isfinite(y))return 5;maxPeak=std::max(maxPeak,std::fabs((double)y));}
 if(maxPeak>1.2)return 6;
 stratt::dsp::TubeColour left,right,reference;
 for(int i=0;i<4096;++i){float x=static_cast<float>(.3*std::sin(i*.07)),r=static_cast<float>(.01*std::cos(i*.11));float y=left.process(x,r,pole,alpha);right.process(-x,.03f,pole,alpha);if(y!=reference.process(x,r,pole,alpha))return 7;}
 if(peak.process(std::numeric_limits<float>::quiet_NaN(),0,pole,alpha)!=0)return 8;
 if(!std::isfinite(peak.process(.25f,.01f,pole,alpha)))return 9;
 std::puts("Valve residual-only DC servo, transparent dry path, headroom and stereo isolation OK");return 0;
}
