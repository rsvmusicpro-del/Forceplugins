#include "dsp/two_pole_filter.h"
#include "cleansweep_cascade.h"
#include "dsp_numerics.h"
#include <cmath>
#include <cstdio>

template<class Filter>
static bool tailIsFlushed(Filter& filter, const char* name)
{
    (void)filter.process(1.0f);
    int consecutiveZeros=0;
    for(int i=0;i<250000;++i) {
        const float y=filter.process(0.0f);
        if(!std::isfinite(y)) {
            std::fprintf(stderr,"%s emitted non-finite tail\n",name);
            return false;
        }
        if(y!=0.0f && std::fabs(y)<1.0e-30f) {
            std::fprintf(stderr,"%s retained a sub-threshold nonzero output: %.9g\n",name,y);
            return false;
        }
        if(y==0.0f) {
            if(++consecutiveZeros>=2048) return true;
        } else {
            consecutiveZeros=0;
        }
    }
    std::fprintf(stderr,"%s did not reach sustained exact silence\n",name);
    return false;
}

int main()
{
    using mpc::dsp::flushDenormal;
    if(flushDenormal(0.999e-30f)!=0.0f || flushDenormal(-0.999e-30f)!=0.0f) return 1;
    if(flushDenormal(1.0e-30f)!=1.0e-30f || flushDenormal(-1.0e-30f)!=-1.0e-30f) return 2;
    if(flushDenormal(0.999e-30)!=0.0 || flushDenormal(-0.999e-30)!=0.0) return 3;
    if(flushDenormal(1.0e-30)!=1.0e-30 || flushDenormal(-1.0e-30)!=-1.0e-30) return 4;

    mpc::dsp::TwoPoleButterworth shared(mpc::dsp::TwoPoleButterworth::Mode::Lowpass);
    shared.setCutoff(44100.0,20.0f);
    if(!tailIsFlushed(shared,"TwoPoleButterworth")) return 5;

    stratt::dsp::CleansweepButterworth cascade1(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
    cascade1.set(44100.0,20.0f,1);
    if(!tailIsFlushed(cascade1,"CleansweepButterworth order 1")) return 6;

    stratt::dsp::CleansweepButterworth cascade2(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
    cascade2.set(44100.0,20.0f,2);
    if(!tailIsFlushed(cascade2,"CleansweepButterworth order 2")) return 7;

    stratt::dsp::CleansweepButterworth cascade3(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
    cascade3.set(44100.0,20.0f,3);
    if(!tailIsFlushed(cascade3,"CleansweepButterworth order 3")) return 8;

    std::puts("StrattTrack/shared recursive DSP denormal tails flush to exact silence");
    return 0;
}
