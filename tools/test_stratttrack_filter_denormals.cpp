#include "dsp/two_pole_filter.h"
#include "cleansweep_cascade.h"
#include "dsp_numerics.h"
#include <cmath>
#include <cstdio>

template<class Filter, class Setup>
static bool tailIsFlushed(Filter& filter, Setup setup, const char* name)
{
    setup(filter);
    (void)filter.process(1.0f);
    bool reachedZero=false;
    for(int i=0;i<250000;++i) {
        const float y=filter.process(0.0f);
        if(!std::isfinite(y)) {
            std::fprintf(stderr,"%s emitted non-finite tail\\n",name);
            return false;
        }
        if(std::fabs(y)<1.0e-30f) {
            if(y!=0.0f) {
                std::fprintf(stderr,"%s retained a sub-threshold nonzero output: %.9g\\n",name,y);
                return false;
            }
            reachedZero=true;
            for(int j=0;j<2048;++j)
                if(filter.process(0.0f)!=0.0f) {
                    std::fprintf(stderr,"%s did not remain at exact zero\\n",name);
                    return false;
                }
            break;
        }
    }
    if(!reachedZero) std::fprintf(stderr,"%s did not reach flushed silence\\n",name);
    return reachedZero;
}

int main()
{
    using mpc::dsp::flushDenormal;
    if(flushDenormal(0.999e-30f)!=0.0f || flushDenormal(-0.999e-30f)!=0.0f) return 1;
    if(flushDenormal(1.0e-30f)!=1.0e-30f || flushDenormal(-1.0e-30f)!=-1.0e-30f) return 2;
    if(flushDenormal(0.999e-30)!=0.0 || flushDenormal(-0.999e-30)!=0.0) return 3;
    if(flushDenormal(1.0e-30)!=1.0e-30 || flushDenormal(-1.0e-30)!=-1.0e-30) return 4;

    mpc::dsp::TwoPoleButterworth shared(mpc::dsp::TwoPoleButterworth::Mode::Lowpass);
    if(!tailIsFlushed(shared,[](auto& f){f.setCutoff(44100.0,20.0f);},"TwoPoleButterworth")) return 5;

    stratt::dsp::CleansweepButterworth cascade(stratt::dsp::CleansweepButterworth::Mode::Lowpass);
    if(!tailIsFlushed(cascade,[](auto& f){f.set(44100.0,20.0f,2);},"CleansweepButterworth")) return 6;

    std::puts("StrattTrack/shared recursive DSP denormal tails flush to exact silence");
    return 0;
}
