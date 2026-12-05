#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "cleansweep_cascade.h"
static double measure(stratt::dsp::CleansweepButterworth::Mode mode,int order,double sr,double fc){
 stratt::dsp::CleansweepButterworth f(mode);f.set(sr,static_cast<float>(fc),order);
 const int total=std::max(static_cast<int>(sr*0.5),20000),begin=total-8192;double in=0,out=0;
 for(int i=0;i<total;++i){const float x=0.1f*static_cast<float>(std::sin(2.0*3.14159265358979323846*fc*i/sr));
  const float y=f.process(x);
  if(!std::isfinite(y)) return -1;
  if(i>=begin){in+=static_cast<double>(x)*x;out+=static_cast<double>(y)*y;}}
 return std::sqrt(out/in);
}
int main(){const double rates[]={8000,44100,48000,96000};
 for(int r=0;r<4;++r)for(int n=1;n<=6;++n){const double sr=rates[r],fc=1000;
  const double hp=measure(stratt::dsp::CleansweepButterworth::Mode::Highpass,n,sr,fc);
  const double lp=measure(stratt::dsp::CleansweepButterworth::Mode::Lowpass,n,sr,fc);
  if(std::fabs(hp-0.7071067811865476)>0.012||std::fabs(lp-0.7071067811865476)>0.012){
   std::fprintf(stderr,"corner mismatch sr=%.0f order=%d HP=%.8f LP=%.8f\n",sr,n,hp,lp);return 1;}
  stratt::dsp::CleansweepButterworth h(stratt::dsp::CleansweepButterworth::Mode::Highpass),l(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
  h.set(sr,static_cast<float>(0.45*sr),6);l.set(sr,static_cast<float>(0.45*sr),6);
  for(int i=0;i<4096;++i){const float x=0.25f*static_cast<float>(std::sin(0.013*i));if(!std::isfinite(h.process(x))||!std::isfinite(l.process(x)))return 2;}
 }
 stratt::dsp::CleansweepButterworth bad(stratt::dsp::CleansweepButterworth::Mode::Lowpass);bad.set(48000,1000,99);
 if(!std::isfinite(bad.process(std::numeric_limits<float>::quiet_NaN())))return 3;
 stratt::dsp::CleansweepButterworth transition(stratt::dsp::CleansweepButterworth::Mode::Highpass);
 transition.set(48000,120.0f,1); if(transition.order()!=1)return 4;
 transition.set(48000,120.0f,6); if(transition.order()!=6)return 5;
 transition.set(48000,120.0f,6); if(transition.order()!=6)return 6;
 // Near-Nyquist LP bypass is transparent; representable 22 kHz remains active.
 for(int order=1;order<=6;++order){
  stratt::dsp::CleansweepButterworth top(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
  top.set(44100.0,22000.0f,order);
  for(int i=0;i<2048;++i){const float x=0.6f*static_cast<float>(std::sin(0.19*i));if(top.process(x)!=x)return 7;}
  stratt::dsp::CleansweepButterworth active(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
  active.set(48000.0,22000.0f,order);
  double in=0.0,out=0.0;
  for(int i=0;i<24000;++i){const float x=0.1f*static_cast<float>(std::sin(2.0*3.14159265358979323846*22000.0*i/48000.0));const float y=active.process(x);if(i>=16000){in+=x*x;out+=y*y;}}
  if(std::fabs(std::sqrt(out/in)-0.7071067811865476)>0.02)return 8;
  top.set(44100.0,1000.0f,order);
  stratt::dsp::CleansweepButterworth fresh(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
  fresh.set(44100.0,1000.0f,order);
  for(int i=0;i<2048;++i){const float x=0.4f*static_cast<float>(std::sin(0.13*i));if(top.process(x)!=fresh.process(x))return 9;}
 }
 // During an order crossfade, the outgoing filter must follow cutoff automation
 // while retaining its recursive history. Compare it with an independently retuned copy.
 for(int mode=0;mode<2;++mode){
  const auto filterMode=mode==0?stratt::dsp::CleansweepButterworth::Mode::Highpass:stratt::dsp::CleansweepButterworth::Mode::Lowpass;
  stratt::dsp::CleansweepButterworth outgoing(filterMode);
  outgoing.set(48000.0,120.0f,2);
  for(int i=0;i<4096;++i) outgoing.process(0.2f*static_cast<float>(std::sin(0.017*i)));
  stratt::dsp::CleansweepButterworth tracked=outgoing, reference=outgoing, frozen=outgoing;
  stratt::dsp::CleansweepButterworth incoming(filterMode); incoming.set(48000.0,700.0f,6);
  double automationDifference=0.0;
  for(int chunk=0;chunk<8;++chunk){
   const float cutoff=chunk%2?1800.0f:700.0f;
   tracked.set(48000.0,cutoff,tracked.order());
   reference.set(48000.0,cutoff,reference.order());
   for(int i=0;i<64;++i){
    const float x=0.2f*static_cast<float>(std::sin(0.031*(chunk*64+i)));
    const float actual=tracked.process(x),expected=reference.process(x),stale=frozen.process(x);
    if(!std::isfinite(actual)||std::fabs(actual-expected)>1.0e-7f)return 10;
    automationDifference+=std::fabs(static_cast<double>(actual-stale));
    (void)incoming.process(x);
   }
  }
  if(automationDifference<0.01)return 11;
 }
 std::puts("StrattTrack Cleansweep Butterworth orders 1-6 and order switching OK");return 0;
}
