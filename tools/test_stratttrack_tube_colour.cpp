#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include "tube_colour.h"

static double residualRms(stratt::dsp::TubeColour& stage,double dryAmplitude,
                          double residualAmplitude,int start,int count,double sr) {
    const double pi=3.14159265358979323846;
    double energy=0.0;
    for(int i=0;i<start+count;++i) {
        const double phase=2.0*pi*997.0*i/sr;
        const float dry=static_cast<float>(dryAmplitude*std::sin(phase));
        const float residual=static_cast<float>(residualAmplitude*std::sin(2.0*phase));
        const float output=stage.process(dry,residual,
            static_cast<float>(std::exp(-2.0*pi*3.0/sr)),
            static_cast<float>(1.0-std::exp(-2.0*pi*18000.0/sr)));
        if(i>=start) {
            const double delta=static_cast<double>(output)-dry;
            energy+=delta*delta;
        }
    }
    return std::sqrt(energy/count);
}

int main(){
 const double pi=3.14159265358979323846,sr=48000.0;
 const float pole=static_cast<float>(std::exp(-2*pi*3.0/sr));
 const auto exactAlpha=[pi](double rate,double cutoff){const double d=1.0-std::cos(2.0*pi*cutoff/rate);return std::sqrt(d*d+2.0*d)-d;};
 const float alpha=static_cast<float>(exactAlpha(sr,18000.0));
 for(double rate: {44100.0,48000.0,96000.0,192000.0,384000.0}){
  const double cutoff=std::min(18000.0,0.45*rate),a=exactAlpha(rate,cutoff),w=2.0*pi*cutoff/rate;
  const double denominator=std::sqrt(1.0+(1.0-a)*(1.0-a)-2.0*(1.0-a)*std::cos(w));
  const double magnitude=a/denominator;
  if(std::fabs(20.0*std::log10(magnitude)+3.01029995664)>1e-8)return 10;
 }
 stratt::dsp::TubeColour transparent; transparent.prepare(static_cast<float>(sr));
 for(int i=0;i<4096;++i){float x=static_cast<float>(.7*std::sin(2*pi*997*i/sr));if(transparent.process(x,0,pole,alpha)!=x)return 1;}
 stratt::dsp::TubeColour dc; dc.prepare(static_cast<float>(sr));
 for(int i=0;i<8192;++i){float x=.125f;if(std::fabs(dc.process(x,0,pole,alpha)-x)>1e-7f)return 2;}
 stratt::dsp::TubeColour servo; servo.prepare(static_cast<float>(sr)); double mean=0; const int n=static_cast<int>(sr*3);
 for(int i=0;i<n;++i){float y=servo.process(0.0f,0.02f,pole,alpha);if(!std::isfinite(y))return 3;if(i>sr*2)mean+=y;}
 mean/=sr;if(std::fabs(mean)>2e-5)return 4;
 stratt::dsp::TubeColour peak; peak.prepare(static_cast<float>(sr));double maxPeak=0;
 for(int i=0;i<48000;++i){float x=static_cast<float>(.95*std::sin(2*pi*997*i/sr));float r=static_cast<float>(.12*std::sin(2*pi*1994*i/sr));float y=peak.process(x,r,pole,alpha);if(!std::isfinite(y))return 5;maxPeak=std::max(maxPeak,std::fabs((double)y));}
 if(maxPeak>1.2)return 6;
 stratt::dsp::TubeColour left,right,reference;
 left.prepare(static_cast<float>(sr));right.prepare(static_cast<float>(sr));reference.prepare(static_cast<float>(sr));
 for(int i=0;i<4096;++i){float x=static_cast<float>(.3*std::sin(i*.07)),r=static_cast<float>(.01*std::cos(i*.11));float y=left.process(x,r,pole,alpha);right.process(-x,.03f,pole,alpha);if(y!=reference.process(x,r,pole,alpha))return 7;}
 if(peak.process(std::numeric_limits<float>::quiet_NaN(),0,pole,alpha)!=0)return 8;
 if(!std::isfinite(peak.process(.25f,.01f,pole,alpha)))return 9;

 // A sustained high programme level compresses only the valve harmonic residual.
 stratt::dsp::TubeColour high,low;
 high.prepare(static_cast<float>(sr));low.prepare(static_cast<float>(sr));
 const double highResidual=residualRms(high,0.95,0.08,static_cast<int>(sr),static_cast<int>(sr/4),sr);
 const double lowResidual=residualRms(low,0.10,0.08,static_cast<int>(sr),static_cast<int>(sr/4),sr);
 if(!(highResidual<lowResidual*0.9))return 11;

 // The supply memory recovers after the programme level falls; it must not latch.
 stratt::dsp::TubeColour recovery; recovery.prepare(static_cast<float>(sr));
 residualRms(recovery,0.95,0.08,0,static_cast<int>(sr),sr);
 const double duringRelease=residualRms(recovery,0.10,0.08,0,static_cast<int>(sr/4),sr);
 const double afterRelease=residualRms(recovery,0.10,0.08,static_cast<int>(sr*2),static_cast<int>(sr/4),sr);
 if(!(afterRelease>duringRelease*1.05))return 12;
 std::puts("Valve residual-only DC servo, supply sag, recovery, transparent dry path and stereo isolation OK");return 0;
}
