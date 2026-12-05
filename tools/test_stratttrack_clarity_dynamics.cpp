#include <cassert>
#include <cmath>
#include <cfloat>
#include <limits>
#include "clarity_dynamics.h"

int main() {
    const double pi=3.14159265358979323846;
    const int n=48000;
    stratt::dsp::ClarityDynamics bypass;
    bypass.prepare(48000.0);
    for(int i=0;i<4096;++i) {
        float l=0.37f*std::sin(2.0*pi*997.0*i/48000.0);
        float r=-0.21f*std::sin(2.0*pi*613.0*i/48000.0);
        const float originalL=l,originalR=r;
        bypass.process(l,r,0.0f);
        assert(l==originalL && r==originalR);
    }

    stratt::dsp::ClarityDynamics active;
    active.prepare(48000.0);
    double inEnergy=0.0,outEnergy=0.0,inLeft=0.0,outLeft=0.0,inRight=0.0,outRight=0.0;
    for(int i=0;i<n;++i) {
        float l=0.8f*std::sin(2.0*pi*3200.0*i/48000.0);
        float r=0.02f*std::sin(2.0*pi*3200.0*i/48000.0);
        const float inL=l,inR=r;
        active.process(l,r,1.0f);
        if(i>12000) {
            inEnergy+=static_cast<double>(inL)*inL+static_cast<double>(inR)*inR;
            outEnergy+=static_cast<double>(l)*l+static_cast<double>(r)*r;
            inLeft+=static_cast<double>(inL)*inL; outLeft+=static_cast<double>(l)*l;
            inRight+=static_cast<double>(inR)*inR; outRight+=static_cast<double>(r)*r;
        }
        assert(std::isfinite(l)&&std::isfinite(r));
    }
    assert(outEnergy<inEnergy*0.90);
    assert(active.envelope()>0.0);
    // The stereo-linked power detector reports RMS, not the waveform peak.
    assert(std::fabs(active.envelope()-(0.8/std::sqrt(2.0)))<0.01);
    stratt::dsp::ClarityDynamics resetCase,freshReset;
    resetCase.prepare(48000.0); freshReset.prepare(48000.0);
    for(int i=0;i<4096;++i) {
        float l=0.7f*std::sin(2.0*pi*3200.0*i/48000.0),r=l;
        resetCase.process(l,r,1.0f);
    }
    assert(resetCase.envelope()>0.0);
    resetCase.reset();
    assert(resetCase.envelope()==0.0);
    float resetL=0.42f,resetR=-0.31f,freshResetL=resetL,freshResetR=resetR;
    resetCase.process(resetL,resetR,1.0f);
    freshReset.process(freshResetL,freshResetR,1.0f);
    assert(resetL==freshResetL && resetR==freshResetR);
    assert(resetCase.envelope()==freshReset.envelope());
    float bypassL=0.25f,bypassR=-0.125f;
    active.process(bypassL,bypassR,0.0f);
    assert(bypassL==0.25f && bypassR==-0.125f);
    assert(active.envelope()==0.0);
    // Re-engagement must not inherit the detector history from before bypass.
    float reengageL=0.0f,reengageR=0.0f;
    active.process(reengageL,reengageR,1.0f);
    assert(reengageL==0.0f && reengageR==0.0f && active.envelope()==0.0);
    // Repeated dry bypass calls must remain equivalent to a freshly cleared
    // instance; the bypass path should not need to clear the same state again.
    stratt::dsp::ClarityDynamics fresh;
    fresh.prepare(48000.0);
    for(int i=0;i<1024;++i) {
        float l=0.3f*std::sin(0.13f*i),r=-0.2f*std::cos(0.17f*i);
        const float originalL=l,originalR=r;
        active.process(l,r,0.0f);
        assert(l==originalL && r==originalR);
    }
    float activeL=0.42f,activeR=-0.31f,freshL=activeL,freshR=activeR;
    active.process(activeL,activeR,1.0f);
    fresh.process(freshL,freshR,1.0f);
    assert(activeL==freshL && activeR==freshR);
    assert(active.envelope()==fresh.envelope());
    // The stronger left channel must not drive a different gain on the right.
    assert(std::fabs(outLeft/inLeft-outRight/inRight)<1.0e-3);

    stratt::dsp::ClarityDynamics low;
    low.prepare(48000.0);
    double lowIn=0.0,lowOut=0.0;
    for(int i=0;i<n;++i) {
        float l=0.8f*std::sin(2.0*pi*500.0*i/48000.0),r=l;
        const float before=l;
        low.process(l,r,1.0f);
        if(i>12000) { lowIn+=static_cast<double>(before)*before; lowOut+=static_cast<double>(l)*l; }
    }
    assert(std::fabs(std::sqrt(lowOut/lowIn)-1.0)<0.002);

    // Every supported host rate must remain finite under rapid amount automation.
    const double rates[]={8000.0,44100.0,48000.0,88200.0,96000.0,192000.0,384000.0};
    for(double rate:rates) {
        stratt::dsp::ClarityDynamics stress;
        stress.prepare(rate);
        for(int i=0;i<20000;++i) {
            const double t=static_cast<double>(i)/rate;
            float l=0.95f*static_cast<float>(std::sin(2.0*pi*std::min(3200.0,0.32*rate)*t));
            float r=0.91f*static_cast<float>(std::sin(2.0*pi*997.0*t+0.3));
            const float amount=(i%127)<63?1.0f:0.0f;
            stress.process(l,r,amount);
            assert(std::isfinite(l)&&std::isfinite(r));
            assert(std::isfinite(stress.envelope()));
        }
    }

    // Alternating full-scale transients can make the filter correction oppose
    // the current sample; narrowing an oversized double must never emit Inf.
    stratt::dsp::ClarityDynamics extreme;
    extreme.prepare(48000.0);
    for(int i=0;i<128;++i) {
        float l=(i&1)?FLT_MAX:-FLT_MAX;
        float r=(i&1)?-FLT_MAX:FLT_MAX;
        extreme.process(l,r,1.0f);
        assert(std::isfinite(l)&&std::isfinite(r));
    }

    float bad=std::numeric_limits<float>::quiet_NaN(),right=0.25f;
    active.process(bad,right,1.0f);
    assert(std::isfinite(bad)&&std::isfinite(right)&&bad==0.0f);
    return 0;
}
