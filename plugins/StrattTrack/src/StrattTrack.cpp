// StrattTrack — transparent SSL-style stereo channel strip for MPC / Force.
// SPDX-License-Identifier: MIT
// Signal flow: preamp -> L/R polarity -> M/S invert -> dual input pan -> Console7 fader ->
// Stereo Doubler -> Rotation -> Bass Mono -> Correlation -> Mono Compatibility -> Width -> HP/LP -> Cleansweep -> Pultec -> graphic EQ ->
// gate -> compressor -> selectable ADAA Drive / clean-bass protection -> Warmth -> Clarity -> Circuit Mix -> Sampler Taste model -> Tape -> Valve -> Velvet -> Out Pan -> Output.
//
// All clean stages use linear gain and stable cookbook biquads. The Drive/Circuit
// control affects only its parallel colour path; the fixed Valve remains
// parameter-free and follows the optional Sampler Taste stage.
// No allocation, locks, I/O or per-sample transcendental functions occur in process().

#include "mpc_plugin.h"
#include "dsp/two_pole_filter.h"
#include "cleansweep_cascade.h"
#include "circuit_adaa.h"
#include "velvet_colour.h"
#include "sampler_taste.h"
#include "tape_colour.h"
#include "tube_colour.h"
#include "mono_compatibility.h"

#include "input_conditioning.h"
#include "clarity_dynamics.h"
#include "dsp/airwindows_console7.h"
#include "dsp_numerics.h"
#include "dsp_summing.h"
#include "stratttrack_metering.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

namespace {
enum P {
    kOutput=0, kPreamp, kPhaseL, kPhaseR, kPanL, kPanR,
    kHpFreq, kLpFreq,
    kGateThresh, kGateRange, kGateAttack, kGateRelease,
    kCompThresh, kCompRatio, kCompAttack, kCompRelease, kCompMakeup,
    kDrive, kCircuitMix, kOutPan,
    kPtLowFreq, kPtLowBoost, kPtLowAtten, kPtHighFreq,
    kPtHighBoost, kPtBandwidth, kPtHighAttenFreq, kPtHighAtten, kConsoleFader, kInvertLR, kWidth, kCorrelation, kBassMono,
    kCsHpEnable, kCsHpFreq, kCsHpOrder, kCsLpEnable, kCsLpFreq, kCsLpOrder,
    kMonoCompatibility, kMonoThreshold,
    kGraphicEq01, kGraphicEq02, kGraphicEq03, kGraphicEq04, kGraphicEq05, kGraphicEq06, kGraphicEq07, kGraphicEq08,
    kGraphicEq09, kGraphicEq10, kGraphicEq11, kGraphicEq12, kGraphicEq13, kGraphicEq14, kGraphicEq15, kGraphicEq16, kCompGR, kToneWarmth, kToneClarity, kGateHold, kVelvetColor, kSamplerTaste, kImagerRotation, kImagerCenter, kImagerDepth, kImagerLowWidth, kImagerMidWidth, kImagerHighWidth, kStereoDoubler, kTape, kDriveModel, kDriveBassProtect, kSamplerModel, kCompDetector, kTruePeak, kLufs, kCount
};
static const float kGraphicEqFrequencies[16] = {250.0f,315.0f,400.0f,500.0f,630.0f,800.0f,1000.0f,1250.0f,1600.0f,2000.0f,2500.0f,3150.0f,4000.0f,5000.0f,6300.0f,8000.0f};
// Preserve the existing per-band fractional-octave width profile; centre changes do not retune Q.
static const float kGraphicEqBandwidthOctaves[16] = {
    0.65535183f,0.66096405f,0.67232409f,0.66096405f,
    0.66096405f,0.66671187f,0.66096405f,0.67232409f,
    0.66096405f,0.66096405f,0.66671187f,0.66096405f,
    0.67232409f,0.66096405f,0.66096405f,0.67807191f
};
constexpr float kGraphicEqBroadBandwidthOctaves=1.9f;
constexpr float kGraphicEqLn2Half=0.34657359028f;
constexpr float kPi=3.14159265358979323846f;
constexpr float kHalfPi=1.57079632679489661923f;
inline float db(float x) { return std::pow(10.0f, x*0.05f); }
inline float finiteClamp(float x,float lo,float hi,float fallback) {
    return std::isfinite(x) ? mpc::clamp(x,lo,hi) : fallback;
}
 // Exact digital -3 dB corner for y[n]=a*x[n]+(1-a)*y[n-1].
 // The exponential approximation increasingly shifts high-frequency shelves
 // upward as the requested corner approaches Nyquist.
 inline float onePoleLowpassAlpha(float sampleRate,float cutoff) {
     if(!std::isfinite(sampleRate)||sampleRate<=0.0f) return 0.0f;
     const double sr=sampleRate;
     const double fc=finiteClamp(cutoff,0.0f,sampleRate*0.49f,0.0f);
     const double omega=2.0*static_cast<double>(kPi)*fc/sr;
     const double d=1.0-std::cos(omega);
     const double alpha=std::sqrt(d*d+2.0*d)-d;
     return static_cast<float>(std::isfinite(alpha)?std::fmax(0.0,std::fmin(1.0,alpha)):0.0);
 }
 // A high-frequency pole whose requested corner is outside the 0.49 Fs
 // design margin must become a true bypass, not a lower-frequency shelf.
 inline float nyquistSafeLowpassAlpha(float sampleRate,float cutoff) {
     if(!std::isfinite(sampleRate)||sampleRate<=0.0f||!std::isfinite(cutoff)) return 1.0f;
     if(cutoff>=0.49f*sampleRate) return 1.0f;
     return onePoleLowpassAlpha(sampleRate,cutoff);
 }
// Hybrid musical/proportional-Q law in octave bandwidth: retain a broad,
// low-ripple response through gentle moves, then progressively focus medium
// and strong corrections toward each band's fractional-octave spacing.
inline float graphicEqBandwidth(float gainDb,int band,float sr,float frequency) {
    const float magnitude=finiteClamp(std::fabs(gainDb),0.0f,12.0f,0.0f);
    constexpr float kGraphicEqFocusStartDb=2.0f;
    constexpr float kGraphicEqFocusEndDb=12.0f;
    const float amount=finiteClamp(
        (magnitude-kGraphicEqFocusStartDb)/(kGraphicEqFocusEndDb-kGraphicEqFocusStartDb),
        0.0f,1.0f,0.0f);
    const float focus=amount*amount*(3.0f-2.0f*amount);
    // Match the graphic-band availability limit below: do not shift an
    // otherwise representable 20 kHz band down to 0.45 * sample rate.
    const float fc=finiteClamp(frequency,10.0f,sr*0.49f,1000.0f);
    const float available=2.0f*std::log2((0.5f*sr)/fc);
    const float limit=finiteClamp(available,0.05f,2.0f,0.667f);
    const float broad=std::fmin(kGraphicEqBroadBandwidthOctaves,limit);
    const float narrow=std::fmin(kGraphicEqBandwidthOctaves[mpc::clamp(band,0,15)],limit);
    return broad+(narrow-broad)*focus;
}
// RBJ's exact bilinear-transform bandwidth relation: 1/Q = 2*sinh((ln2/2)*BW*w0/sin(w0)).
inline float graphicEqQ(float sr,float frequency,float bandwidthOctaves) {
    const float fc=finiteClamp(frequency,10.0f,sr*0.49f,1000.0f);
    // Keep the bilinear-transform inversion in double precision: the upper
    // bands operate close to Nyquist, where float cancellation in sin(w0)
    // needlessly perturbs the adaptive bandwidth and pole locations.
    const double w0=2.0*static_cast<double>(kPi)*fc/sr;
    const double sinW0=std::sin(w0);
    const double frequencyWarp=w0/std::fmax(sinW0,1.0e-12);
    const double bandwidth=finiteClamp(bandwidthOctaves,0.05f,2.0f,0.667f);
    const double argument=static_cast<double>(kGraphicEqLn2Half)*bandwidth*frequencyWarp;
    const double q=1.0/(2.0*std::sinh(argument));
    return static_cast<float>(std::isfinite(q)?std::fmax(0.25,std::fmin(8.0,q)):0.7071067811865476);
}
struct Smooth {
    float v=0.0f;
    float next(float target,float c) {
        if(!std::isfinite(v)) v=std::isfinite(target)?target:0.0f;
        if(!std::isfinite(target)) target=v;
        c=finiteClamp(c,0.0f,1.0f,0.0f);
        v += c*(target-v);
        if(!std::isfinite(v)) v=target;
        return v;
    }
    void snap(float x) { v=std::isfinite(x)?x:0.0f; }
};
struct Biquad {
    float b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    bool active=false;
    // Normalize in double precision, then apply the second-order Jury/Schur
    // stability conditions to the coefficients that will actually be stored.
    // Invalid designs leave the last known-good coefficients untouched.
    void set(double nb0,double nb1,double nb2,double na0,double na1,double na2) {
        if(!std::isfinite(nb0)||!std::isfinite(nb1)||!std::isfinite(nb2)||
           !std::isfinite(na0)||!std::isfinite(na1)||!std::isfinite(na2)||std::fabs(na0)<1.0e-12) return;
        const double inv=1.0/na0;
        const float fb0=static_cast<float>(nb0*inv), fb1=static_cast<float>(nb1*inv), fb2=static_cast<float>(nb2*inv);
        const float fa1=static_cast<float>(na1*inv), fa2=static_cast<float>(na2*inv);
        if(!std::isfinite(fb0)||!std::isfinite(fb1)||!std::isfinite(fb2)||
           !std::isfinite(fa1)||!std::isfinite(fa2)||
           !(std::fabs(fa2)<1.0f && (1.0f+fa1+fa2)>1.0e-7f && (1.0f-fa1+fa2)>1.0e-7f)) return;
        // Exact unity sections are common at neutral EQ/tone settings. Retire
        // their recurrence and clear stale memory so the sample loop can bypass
        // them entirely; any later non-neutral coefficient design reactivates it.
        if(fb0==1.0f && fb1==fa1 && fb2==fa2) {
            b0=1.0f; b1=b2=a1=a2=0.0f;
            z1=z2=0.0f;
            active=false;
            return;
        }
        b0=fb0; b1=fb1; b2=fb2; a1=fa1; a2=fa2;
        active=true;
    }
    void bell(float sr,float f,float q,float gainDb) {
        // A zero-dB bell is an exact identity. Retire its recurrence without
        // paying for transcendental coefficient design on neutral EQ bands.
        if(gainDb==0.0f) { set(1.0,0.0,0.0,1.0,0.0,0.0); return; }
        // An unavailable graphic-EQ band must be neutral, not folded down
        // onto the last audible band at low sample rates.
        if(std::isfinite(sr)&&sr>0.0f&&std::isfinite(f)&&f>=sr*0.49f) {
            set(1.0,0.0,0.0,1.0,0.0,0.0);
            return;
        }
        // 0.49 * Fs retains valid upper graphic-EQ centres (notably 20 kHz
        // at 44.1 kHz); the Nyquist-limited bandwidth and Jury guard keep the
        // resulting digital section bounded and stable.
        f=finiteClamp(f,10.0f,sr*0.49f,1000.0f);
        q=finiteClamp(q,0.25f,8.0f,0.7071f);
        gainDb=finiteClamp(gainDb,-24.0f,24.0f,0.0f);
        const double A=std::pow(10.0,static_cast<double>(gainDb)/40.0);
        const double w=2.0*static_cast<double>(kPi)*f/sr, c=std::cos(w), sn=std::sin(w);
        const double alpha=sn/(2.0*static_cast<double>(q));
        set(1.0+alpha*A,-2.0*c,1.0-alpha*A,1.0+alpha/A,-2.0*c,1.0-alpha/A);
    }
    // Parallel-RLC resonant boost: direct path plus a unity-peak band-pass.
    void resonantBoost(float sr,float f,float q,float gainDb) {
        // Zero resonant boost is exactly unity; avoid pow/trig design work.
        if(gainDb==0.0f) { set(1.0,0.0,0.0,1.0,0.0,0.0); return; }
        if(std::isfinite(sr)&&sr>0.0f&&std::isfinite(f)&&f>=sr*0.49f) {
            set(1.0,0.0,0.0,1.0,0.0,0.0);
            return;
        }
        f=finiteClamp(f,10.0f,sr*0.49f,1000.0f);
        q=finiteClamp(q,0.25f,8.0f,0.7071f);
        // Keep the entire resonant branch design in double precision. This
        // matters most for the upper Pultec bands near Nyquist, where float
        // trigonometry and normalization needlessly perturb the pole locations.
        const double w=2.0*static_cast<double>(kPi)*static_cast<double>(f)/static_cast<double>(sr);
        const double c=std::cos(w), s=std::sin(w);
        const double alpha=s/(2.0*static_cast<double>(q));
        const double a0=1.0+alpha, a1=-2.0*c, a2=1.0-alpha;
        const double branch=std::pow(10.0,static_cast<double>(gainDb)/20.0)-1.0;
        set(a0+branch*alpha,a1,a2-branch*alpha,a0,a1,a2);
    }
    void shelf(float sr,float f,float gainDb,bool high) {
        // A zero-dB shelf is an exact identity and needs no coefficient design.
        if(gainDb==0.0f) { set(1.0,0.0,0.0,1.0,0.0,0.0); return; }
        if(high&&std::isfinite(sr)&&sr>0.0f&&std::isfinite(f)&&f>=sr*0.49f) {
            set(1.0,0.0,0.0,1.0,0.0,0.0);
            return;
        }
        f=finiteClamp(f,10.0f,sr*(high?0.49f:0.45f),1000.0f);
        // RBJ shelf coefficients are designed in double precision and only
        // quantized once by set(), matching the bell-filter stability path.
        const double A=std::pow(10.0,static_cast<double>(gainDb)/40.0);
        const double w=2.0*static_cast<double>(kPi)*static_cast<double>(f)/static_cast<double>(sr);
        const double c=std::cos(w), s=std::sin(w);
        const double alpha=s*0.5*1.4142135623730951, beta=2.0*std::sqrt(A)*alpha;
        if (!high)
            set(A*((A+1)-(A-1)*c+beta),2*A*((A-1)-(A+1)*c),
                A*((A+1)-(A-1)*c-beta),(A+1)+(A-1)*c+beta,
                -2*((A-1)+(A+1)*c),(A+1)+(A-1)*c-beta);
        else
            set(A*((A+1)+(A-1)*c+beta),-2*A*((A-1)+(A+1)*c),
                A*((A+1)+(A-1)*c-beta),(A+1)-(A-1)*c+beta,
                2*((A-1)-(A+1)*c),(A+1)-(A-1)*c-beta);
    }
    void pass(float sr,float f,bool high) {
        f=finiteClamp(f,10.0f,sr*0.45f,1000.0f);
        const float w=2.0f*kPi*f/sr,c=std::cos(w),s=std::sin(w);
        const float alpha=s/(2.0f*0.70710678f);
        if(high) set((1+c)*0.5f,-(1+c),(1+c)*0.5f,1+alpha,-2*c,1-alpha);
        else set((1-c)*0.5f,1-c,(1-c)*0.5f,1+alpha,-2*c,1-alpha);
    }
    float run(float x) {
        if(!active) return std::isfinite(x)?stratt::dsp::flushDenormal(x):0.0f;
        const float y=b0*x+z1;
        z1=b1*x-a1*y+z2; z2=b2*x-a2*y;
        if(!std::isfinite(y)||!std::isfinite(z1)||!std::isfinite(z2)){z1=z2=0;return 0;}
        // Flush recursive tails far below the audio floor: ARM CPUs can otherwise
        // pay a disproportionate cost when biquad memories enter subnormal range.
        z1=stratt::dsp::flushDenormal(z1);
        z2=stratt::dsp::flushDenormal(z2);
        return stratt::dsp::flushDenormal(y);
    }
    void reset(){z1=z2=0;}
};
// Even antiderivative of softClip(). The polynomial is integrated exactly,
// so the ADAA divided difference remains the analytic interval average.
static inline double softClipIntegral(double x)
{
    const double a = std::fabs(x);
    if (a <= 1.0) return 0.5 * a * a;
    if (a >= 2.0) return 1.85 + 1.5 * (a - 2.0);
    const double t = a - 1.0;
    const double t2 = t * t;
    return 0.5 + t + 0.5 * t2 - 0.25 * t2 * t2 + 0.1 * t2 * t2 * t;
}

// Integral of softClip(x)^2, required for the asymmetric even-harmonic term.
// The transition polynomial is integrated analytically (degree 9).
static inline double softClipSquareIntegral(double x)
{
    const double a = std::fabs(x);
    if (a <= 1.0)
        return std::copysign(a * a * a / 3.0, x);
    if (a >= 2.0)
        return std::copysign((5491.0 / 2520.0) + 2.25 * (a - 2.0), x);

    const double t = a - 1.0;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double t4 = t2 * t2;
    const double t5 = t4 * t;
    const double t6 = t3 * t3;
    const double t7 = t6 * t;
    const double t8 = t4 * t4;
    const double t9 = t8 * t;
    const double integral = t + t2 + t3 / 3.0 - 0.5 * t4 - 0.2 * t5
                          + t6 / 6.0 + t7 / 7.0 - t8 / 8.0 + t9 / 36.0;
    return std::copysign(1.0 / 3.0 + integral, x);
}

// Point value of the asymmetric static transfer used by the ADAA integrator.
static inline double softClipTransfer(double x, double asymmetry)
{
    const double a = std::fabs(x);
    double shaped;
    if (a <= 1.0) shaped = x;
    else if (a >= 2.0) shaped = std::copysign(1.5, x);
    else
    {
        const double t = a - 1.0;
        shaped = std::copysign(1.0 + t - t * t * t + 0.5 * t * t * t * t, x);
    }
    return shaped + asymmetry * shaped * shaped;
}

constexpr double kTriodeBlend=0.32;
constexpr double kMediumMuScale=1.18;
constexpr double kHighMuAsymmetry=0.042;
constexpr double kMediumMuAsymmetry=0.074;

// Normalized ECC83-like high-mu + 6SN7-like medium-mu curve blend.
static inline double tubeTransfer(double x)
{
    return (1.0-kTriodeBlend)*softClipTransfer(x,kHighMuAsymmetry)
         +kTriodeBlend*softClipTransfer(x*kMediumMuScale,kMediumMuAsymmetry)/kMediumMuScale;
}
static inline double tubeIntegral(double x)
{
    const double k=kMediumMuScale;
    const double hi=softClipIntegral(x)+kHighMuAsymmetry*softClipSquareIntegral(x);
    const double med=softClipIntegral(k*x)/(k*k)
                    +kMediumMuAsymmetry*softClipSquareIntegral(k*x)/(k*k);
    return (1.0-kTriodeBlend)*hi+kTriodeBlend*med;
}

// Five-point Gauss-Legendre is exact for each degree-eight polynomial segment.
static inline double integrateShortTubeInterval(double lo,double hi)
{
    constexpr double nodes[2]={0.53846931010568309104,0.90617984593866399280};
    constexpr double weights[3]={0.56888888888888888889,0.47862867049936646804,0.23692688505618908751};
    constexpr double boundaries[9]={-2.0,-2.0/kMediumMuScale,-1.0,-1.0/kMediumMuScale,
                                     0.0,1.0/kMediumMuScale,1.0,2.0/kMediumMuScale,2.0};
    double integral=0.0, start=lo;
    for(double boundary:boundaries) {
        if(boundary<=start||boundary>=hi) continue;
        const double mid=0.5*(start+boundary), half=0.5*(boundary-start);
        const double p0=tubeTransfer(mid-nodes[0]*half)+tubeTransfer(mid+nodes[0]*half);
        const double p1=tubeTransfer(mid-nodes[1]*half)+tubeTransfer(mid+nodes[1]*half);
        integral+=half*(weights[0]*tubeTransfer(mid)+weights[1]*p0+weights[2]*p1);
        start=boundary;
    }
    const double mid=0.5*(start+hi), half=0.5*(hi-start);
    const double p0=tubeTransfer(mid-nodes[0]*half)+tubeTransfer(mid+nodes[0]*half);
    const double p1=tubeTransfer(mid-nodes[1]*half)+tubeTransfer(mid+nodes[1]*half);
    return integral+half*(weights[0]*tubeTransfer(mid)+weights[1]*p0+weights[2]*p1);
}

// First-order ADAA, with quadrature for very short intervals to avoid cancellation.
static inline float adaaTube(float x,float previousX)
{
    const double xd=x, pd=previousX, delta=xd-pd, ad=std::fabs(delta);
    if(ad==0.0) return static_cast<float>(tubeTransfer(xd));
    const double scale=std::fmax(1.0,std::fmax(std::fabs(xd),std::fabs(pd)));
    if(ad<=1.0e-4*scale) {
        const double ax=std::fabs(xd), ap=std::fabs(pd);
        const double midpoint=0.5*(xd+pd);
        const double d2=delta*delta;
        // Quiet programme samples remain in the two linear branches: exact
        // quadratic ADAA avoids the multi-node fallback on the common path.
        if(ax<=1.0/kMediumMuScale && ap<=1.0/kMediumMuScale) {
            const double eta=(1.0-kTriodeBlend)*kHighMuAsymmetry
                            +kTriodeBlend*kMediumMuAsymmetry*kMediumMuScale;
            return static_cast<float>(midpoint+eta*(midpoint*midpoint+d2/12.0));
        }
        // Both branches are constant beyond the outer knee on the same polarity.
        if(ax>=2.0 && ap>=2.0 && std::signbit(xd)==std::signbit(pd)) {
            const double sign=std::signbit(xd)?-1.0:1.0;
            const double plateau=(1.0-kTriodeBlend)*(sign*1.5+kHighMuAsymmetry*2.25)
                +kTriodeBlend*(sign*1.5+kMediumMuAsymmetry*2.25)/kMediumMuScale;
            return static_cast<float>(plateau);
        }
        const double lo=std::fmin(xd,pd), hi=std::fmax(xd,pd);
        return static_cast<float>(integrateShortTubeInterval(lo,hi)/(hi-lo));
    }
    return static_cast<float>((tubeIntegral(xd)-tubeIntegral(pd))/delta);
}


struct Channel {
    mpc::dsp::TwoPoleButterworth hp{mpc::dsp::TwoPoleButterworth::Mode::Highpass};
    mpc::dsp::TwoPoleButterworth lp{mpc::dsp::TwoPoleButterworth::Mode::Lowpass};
    Biquad graphic[16],ptHighBoost,ptLfInteraction;
    Biquad toneWarmthLow,toneWarmthHigh,toneClarityLow,toneClarityPresence;
    Biquad driveToneWarmthLow,driveToneWarmthHigh,driveToneClarityLow,driveToneClarityPresence;
    Biquad driveMidHp,driveMidLp;
    stratt::dsp::InputDcBlocker inputDc;
    stratt::dsp::Console7Channel console;
    stratt::dsp::CircuitAdaa circuit;
    stratt::dsp::VelvetColour velvet;
    stratt::dsp::SamplerTaste samplerTaste;
    stratt::dsp::TapeColour tape;
    stratt::dsp::CleansweepButterworth csHp{stratt::dsp::CleansweepButterworth::Mode::Highpass};
    stratt::dsp::CleansweepButterworth csHpOld{stratt::dsp::CleansweepButterworth::Mode::Highpass};
    stratt::dsp::CleansweepButterworth csLp{stratt::dsp::CleansweepButterworth::Mode::Lowpass};
    stratt::dsp::CleansweepButterworth csLpOld{stratt::dsp::CleansweepButterworth::Mode::Lowpass};
    float ptLowBoostState=0,ptLowAttenState=0,ptHighAttenState=0;
    float driveBassLowState=0.0f;
    float previousTubeInput=0.0f;
    bool hasPreviousTubeInput=false;
    stratt::dsp::TubeColour tubeColour;
    void reset(){inputDc.reset();console.reset();circuit.reset();velvet.reset();samplerTaste.reset();tape.reset();hp.reset();lp.reset();csHp.reset();csHpOld.reset();csLp.reset();csLpOld.reset();for(int i=0;i<16;++i) graphic[i].reset();
        ptHighBoost.reset();ptLfInteraction.reset();
        toneWarmthLow.reset();toneWarmthHigh.reset();toneClarityLow.reset();toneClarityPresence.reset();
        driveToneWarmthLow.reset();driveToneWarmthHigh.reset();driveToneClarityLow.reset();driveToneClarityPresence.reset();
        driveMidHp.reset();driveMidLp.reset();
        ptLowBoostState=ptLowAttenState=ptHighAttenState=0;
        driveBassLowState=0.0f;
        previousTubeInput=0.0f;
        hasPreviousTubeInput=false;
        tubeColour.reset();}
    float tubeStage(float x,float pole,float hfAlpha) {
        // Fail closed on corrupted upstream state and bound the ADAA input so
        // one pathological sample cannot poison the antiderivative or DC memory.
        if(!std::isfinite(x)) {
            previousTubeInput=0.0f;
            hasPreviousTubeInput=false;
            tubeColour.reset();
            return 0.0f;
        }
        x=mpc::clamp(x,-64.0f,64.0f);
        constexpr float tubeDrive=1.15f;
        const float driven=x*tubeDrive;
        const float previous=hasPreviousTubeInput?previousTubeInput:driven;
        const float shaped=adaaTube(driven,previous)/tubeDrive;
        const float linearReference=hasPreviousTubeInput?0.5f*(x+previous/tubeDrive):x;
        previousTubeInput=stratt::dsp::flushDenormal(driven);
        hasPreviousTubeInput=true;
        // Remove the matching first-order ADAA identity midpoint. Only the
        // generated harmonics enter the Valve DC servo and HF shading.
        const float nonlinearResidual=shaped-linearReference;
        return tubeColour.process(x,nonlinearResidual,pole,hfAlpha);
    }
    float velvetStage(float x,float amount,float lowpassAlpha,float dcPole) {
        return velvet.process(x,amount,lowpassAlpha,dcPole);
    }
};
inline float coeff(float ms,float sr) {
    ms=finiteClamp(ms,0.1f,2000.0f,10.0f);
    return std::exp(-1.0f/(0.001f*ms*sr));
}
// Ratio-independent compressor tables are prepared before audio starts.
constexpr float kCompCurveMinOver=0.5f;
constexpr float kCompCurveMaxOver=8388608.0f;
constexpr int kCompCurveIntervals=1024;
constexpr float kCompGainDbStep=0.05f;
constexpr float kCompGainDbMax=132.0f;
constexpr int kCompGainDbIntervals=2640;
inline float compressorReductionDbFromOver(float linearOver) {
    const float over=finiteClamp(linearOver,0.0f,1.0e12f,0.0f);
    const float overDb=20.0f*std::log10(std::fmax(over,1.0e-12f));
    if(overDb>=3.0f) return overDb;
    if(overDb>-3.0f) {
        const float kneePosition=overDb+3.0f;
        return kneePosition*kneePosition/12.0f;
    }
    return 0.0f;
}
// Reference transfer retained for regression checks; process() uses prepared tables.
inline float compressorGainFromRatio(float linearOver,float ratio) {
    const float over=finiteClamp(linearOver,0.0f,1.0e12f,0.0f);
    ratio=finiteClamp(ratio,1.0f,20.0f,1.0f);
    const float overDb=20.0f*std::log10(std::fmax(over,1.0e-12f));
    constexpr float kneeDb=6.0f;
    constexpr float halfKnee=0.5f*kneeDb;
    const float slope=1.0f-1.0f/ratio;
    float reductionDb=0.0f;
    if(overDb>=halfKnee) reductionDb=slope*overDb;
    else if(overDb>-halfKnee) {
        const float kneePosition=overDb+halfKnee;
        reductionDb=slope*kneePosition*kneePosition/(2.0f*kneeDb);
    }
    return db(-reductionDb);
}
// Gate opening follows Attack; gate closing follows Release.
inline float gateGainStep(float current,float target,float attackCoefficient,float releaseCoefficient) {
    current=finiteClamp(current,0.0f,1.0f,1.0f);
    target=finiteClamp(target,0.0f,1.0f,1.0f);
    const float coefficient=target>current?attackCoefficient:releaseCoefficient;
    return coefficient*current+(1.0f-coefficient)*target;
}
inline float panL(float p) { return std::cos((p+1.0f)*kHalfPi*0.5f); }
inline float panR(float p) { return std::sin((p+1.0f)*kHalfPi*0.5f); }
inline float smoothLog(float x,float t,float a){x=finiteClamp(x,1,192000,1000);t=finiteClamp(t,1,192000,x);return std::exp(std::log(x)+a*(std::log(t)-std::log(x)));}
inline float ptLowFrequency(int i){static const float f[]={20,30,60,100};return f[mpc::clamp(i,0,3)];}
inline float ptHighFrequency(int i){static const float f[]={3000,4000,5000,8000,10000,12000,16000};return f[mpc::clamp(i,0,6)];}
inline float ptHighAttenFrequency(int i){static const float f[]={5000,10000,20000};return f[mpc::clamp(i,0,2)];}

class StrattTrack : public mpc::Plugin {
public:
    StrattTrack():mpc::Plugin(makeInfo()) {
        addParam(mpc::floatParam("output","Output",-24,24,0,"dB",2));
        addParam(mpc::floatParam("preamp","Preamp",-18,18,0,"dB",2));
        addParam(mpc::boolParam("phase_l","Phase L",false));
        addParam(mpc::boolParam("phase_r","Phase R",false));
        addParam(mpc::floatParam("pan_l","Pan L",-100,100,-100,"%",3));
        addParam(mpc::floatParam("pan_r","Pan R",-100,100,100,"%",3));
        addParam(mpc::logParam("hp_freq","HP Freq",20,1000,20,"Hz",0));
        addParam(mpc::logParam("lp_freq","LP Freq",1000,22000,22000,"Hz",0));
        addParam(mpc::floatParam("gate_thresh","Gate Thresh",-80,0,-80,"dB",2));
        addParam(mpc::floatParam("gate_range","Gate Range",0,80,60,"dB",2));
        addParam(mpc::floatParam("gate_attack","Gate Attack",0.1f,100,1,"ms",2));
        addParam(mpc::floatParam("gate_release","Gate Release",5,1000,120,"ms",2));
        addParam(mpc::floatParam("comp_thresh","Comp Thresh",-40,0,0,"dB",2));
        addParam(mpc::floatParam("comp_ratio","Comp Ratio",1,20,2," :1",2));
        addParam(mpc::floatParam("comp_attack","Comp Attack",0.1f,100,10,"ms",2));
        addParam(mpc::floatParam("comp_release","Comp Release",5,1000,100,"ms",2));
        addParam(mpc::floatParam("comp_makeup","Comp Makeup",0,24,0,"dB",2));
        addParam(mpc::floatParam("drive","Drive",0,100,0,"%",2));
        addParam(mpc::floatParam("circuit_mix","Circuit Mix",0,100,0,"%",2));
        addParam(mpc::floatParam("out_pan","Out Pan",-100,100,0,"%",3));
        // Pulse Techniques EQP-1A equalizer controls.
        addParam(mpc::choiceParam("pt_lf_freq","Low Frequency",{"20","30","60","100"},2));
        addParam(mpc::floatParam("pt_lf_boost","LF Boost",0,13.5f,0,"dB",2));
        addParam(mpc::floatParam("pt_lf_atten","LF Attenuation",0,17.5f,0,"dB",2));
        addParam(mpc::choiceParam("pt_hf_freq","High Frequency",{"3k","4k","5k","8k","10k","12k","16k"},2));
        addParam(mpc::floatParam("pt_hf_boost","HF Boost",0,18,0,"dB",2));
        addParam(mpc::floatParam("pt_bandwidth","HF Bandwidth (Q)",0,100,50,"%",2));
        addParam(mpc::choiceParam("pt_hf_atten_freq","HF Attenuation Frequency",{"5k","10k","20k"},1));
        addParam(mpc::floatParam("pt_hf_atten","HF Attenuation",0,16,0,"dB",2));
        addParam(mpc::floatParam("console_fader","Console Fader",0,1,0.772f,"",4));
        // Input-channel stereo controls.
        addParam(mpc::boolParam("invert_lr","Invert L-R",false));
        addParam(mpc::floatParam("width","Width",0,200,100,"%",3));
        addParam(mpc::floatParam("correlation","Correlation",0,100,0,"%",3));
        addParam(mpc::logParam("bass_mono","Bass Mono",20,400,120,"Hz",1));
        // Independent second serial filter bank; disabled by default for transparent recall.
        addParam(mpc::boolParam("cs_hp_on","CS HP On",false));
        addParam(mpc::logParam("cs_hp_freq","CS HP Freq",20,11000,20,"Hz",0));
        addParam(mpc::choiceParam("cs_hp_order","CS HP Ord",{"1","2","3","4","5","6"},0));
        addParam(mpc::boolParam("cs_lp_on","CS LP On",false));
        addParam(mpc::logParam("cs_lp_freq","CS LP Freq",20,22000,22000,"Hz",0));
        addParam(mpc::choiceParam("cs_lp_order","CS LP Ord",{"1","2","3","4","5","6"},0));
        // Mono-protection controls.
        addParam(mpc::choiceParam("mono_compatibility","Mono Compatibility",{"Off","Auto","Full"},0));
        addParam(mpc::floatParam("mono_threshold","Mono Threshold",0,100,50,"%",3));
        // Fixed-frequency 16-band graphic EQ controls.
        addParam(mpc::floatParam("eq_20","250 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_31_5","315 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_50","400 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_80","500 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_125","630 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_200","800 Hz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_315","1 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_500","1.25 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_800","1.6 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_1250","2 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_2000","2.5 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_3150","3.15 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_5000","4 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_8000","5 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_12500","6.3 kHz",-12,12,0,"dB",2));
        addParam(mpc::floatParam("eq_20000","8 kHz",-12,12,0,"dB",2));
        // Non-automatable host telemetry: positive dB magnitude of compressor gain reduction.
        mpc::Param compGr = mpc::floatParam("comp_gr","Comp GR",0,132,0,"dB",1);
        compGr.automatable = false;
        compGr.transient = true;
        addParam(compGr);
        // Broad tone-shaping controls; neutral defaults keep the signal transparent.
        addParam(mpc::floatParam("tone_warmth","Warmth",0,100,0,"%",2));
        addParam(mpc::floatParam("tone_clarity","Clarity",0,100,0,"%",2));
        addParam(mpc::floatParam("gate_hold","Gate Hold",0,250,40,"ms",2));
        // Airwindows-inspired subtle warm/shaded colour; zero is a true bypass.
        addParam(mpc::floatParam("velvet_color","Velvet",0,100,0,"%",2));
        // Vintage-sampler texture control; default zero preserves a clean signal.
        addParam(mpc::floatParam("sampler_taste","Sampler Taste",0,100,0,"%",2));
        // Stereo-image controls.
        addParam(mpc::floatParam("imager_rotation","Rotation",-180,180,0,"deg",1));
        addParam(mpc::floatParam("imager_center","Center",-12,12,0,"dB",1));
        addParam(mpc::floatParam("imager_depth","Depth",0,100,0,"%",1));
        addParam(mpc::floatParam("imager_low_width","Low Width",0,200,100,"%",1));
        addParam(mpc::floatParam("imager_mid_width","Mid Width",0,200,100,"%",1));
        addParam(mpc::floatParam("imager_high_width","High Width",0,200,100,"%",1));
        // Optional mono-to-stereo enhancement.
        addParam(mpc::boolParam("stereo_doubler","Stereo Doubler",false));
        // Appended to preserve all existing parameter identities and indices.
        addParam(mpc::floatParam("tape","Tape",0,100,0,"%",2));
        // New controls are appended: existing parameter IDs, automation and MPC Sample mappings stay fixed.
        addParam(mpc::choiceParam("drive_model","Drive Model",{"Console","Tube","Klon","Mid OD","RAT","Fuzz"},0));
        addParam(mpc::floatParam("drive_bass_protect","Drive Bass",0,100,0,"%",2));
        addParam(mpc::choiceParam("sampler_model","Sampler Model",{"Classic","MPC60","SP1200","S950"},0));
        // Peak remains the compatibility default; RMS is a selectable power-domain detector.
        addParam(mpc::choiceParam("comp_detector","Comp Detector",{"Peak","RMS"},0));
        mpc::Param truePeakParam=mpc::floatParam("true_peak","True Peak",-120,30,-120,"dBTP",1);
        truePeakParam.transient=truePeakParam.automatable=false; addParam(truePeakParam);
        mpc::Param loudnessParam=mpc::floatParam("loudness","Loudness",-120,24,-120,"LUFS",1);
        loudnessParam.transient=loudnessParam.automatable=false; addParam(loudnessParam);
        addProgram("Clean", {
            0, 0, 0, 0, -100, 100, 20, 22000, -80, 60, 1, 120,
            0, 2, 10, 100, 0, 0, 0, 0, 2, 0, 0, 2,
            0, 50, 1, 0, 0.772f, 0, 100, 0, 120, 0, 20, 0,
            0, 22000, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0,
            0, 100, 0, 0, 0, 0, 100, 100, 100, 0, 0, 0, 0, 0, 0, -120, -120
        });
        // Lookup data is immutable and built before the host can start process().
        buildCompressorTables();
    }
    // Host-facing text formatter; called by the UI, not the real-time audio callback.
    bool formatValue(int index,float plainValue,std::string& out) override {
        char buffer[24];
        if(index==kCompGR) {
            std::snprintf(buffer,sizeof(buffer),"%.1f dB",finiteClamp(plainValue,0.0f,kCompGainDbMax,0.0f));
        } else if(index==kTruePeak) {
            std::snprintf(buffer,sizeof(buffer),"%.1f dBTP",finiteClamp(plainValue,-120.0f,30.0f,-120.0f));
        } else if(index==kLufs) {
            std::snprintf(buffer,sizeof(buffer),"%.1f LUFS",finiteClamp(plainValue,-120.0f,24.0f,-120.0f));
        } else return false;
        out=buffer;
        return true;
    }
    void prepare(double sr,int) override {
        sr_=(std::isfinite(sr)&&sr>=8000.0&&sr<=384000.0)?static_cast<float>(sr):44100.0f;
        stereoDoubler_.prepare(sr_);
        truePeakMeter_.reset();
        loudnessMeter_.prepare(sr_);
        valveDcCoef_=std::exp(-2.0f*kPi*3.0f/sr_);
        tubeHfAlpha_=nyquistSafeLowpassAlpha(sr_,18000.0f);
        velvetHfAlpha_=nyquistSafeLowpassAlpha(sr_,13500.0f);
        driveBassAlpha_=onePoleLowpassAlpha(sr_,140.0f);
        phaseFallbackAlpha_=1.0f-std::exp(-1.0f/(0.001f*sr_));
        phaseWaitLimit_=mpc::clamp(static_cast<int>(sr_*0.020f),1,20000);
        for(auto &c:ch_) { c.inputDc.prepare(sr_,2.0); c.console.prepare(sr_); c.samplerTaste.prepare(sr_); c.tape.prepare(sr_); c.tubeColour.prepare(sr_); c.driveMidHp.pass(sr_,720.0f,true); c.driveMidLp.pass(sr_,5200.0f,false); }
        reset();
        // Host/effect pointers are assigned by createEffect() before prepare().
        // Start the meter worker here, never from the real-time process callback.
        startMeterThread();
    }
    ~StrattTrack() override {
        stopMeter_.store(true,std::memory_order_release);
        meterWake_.notify_all();
        if(meterThread_.joinable()) meterThread_.join();
    }
    void reset() override {
        for(auto &c:ch_) c.reset();
        stereoDoubler_.reset();
        monoDoublerMix_.snap(0.0f);
        imagerBandSafety_.snap(1.0f);
        imagerMidPower_=imagerNeutralSidePower_=imagerProcessedSidePower_=0.0f;
        detector_=compRmsDetector_=compRmsEnvelope_=gateDetector_=0.0f; gateGain_=compGain_=1.0f; gateOpen_=true; gateHoldRemaining_=0;
        compGainOut_.store(1.0f,std::memory_order_relaxed);
        truePeakMeter_.reset();
        loudnessMeter_.reset();
        // Host state can be restored before prepare/reset. Never seed a smoother
        // with NaN/Inf: one invalid initial value would otherwise poison it forever.
        output_.snap(db(finiteClamp(get(kOutput),-24,24,0)));
        consoleFader_.snap(finiteClamp(get(kConsoleFader),0,1,0.772f));
        preamp_.snap(db(finiteClamp(get(kPreamp),-18,18,0)));
        circuitMix_.snap(finiteClamp(get(kCircuitMix),0,100,0)*0.01f);
        gateThreshDb_.snap(finiteClamp(get(kGateThresh),-80,0,-80));
        gateRangeDb_.snap(finiteClamp(get(kGateRange),0,80,60));
        compThreshDb_.snap(finiteClamp(get(kCompThresh),-40,0,0));
        compRatio_.snap(finiteClamp(get(kCompRatio),1,20,2));
        compDetectorMode_.snap(finiteClamp(static_cast<float>(getInt(kCompDetector)),0,1,0));
        compMakeupDb_.snap(finiteClamp(get(kCompMakeup),0,24,0));
        drive_.snap(finiteClamp(get(kDrive),0,100,0)*0.01f);
        driveModel_.snap(finiteClamp(static_cast<float>(getInt(kDriveModel)),0,5,0));
        driveBassProtect_.snap(finiteClamp(get(kDriveBassProtect),0,100,0)*0.01f);
        panL_.snap(finiteClamp(get(kPanL),-100,100,-100)*0.01f);
        panR_.snap(finiteClamp(get(kPanR),-100,100,100)*0.01f);
        outPan_.snap(finiteClamp(get(kOutPan),-100,100,0)*0.01f);
        phaseGain_[0]=phaseTarget_[0]=getBool(kPhaseL)?-1.0f:1.0f;
        phaseGain_[1]=phaseTarget_[1]=getBool(kPhaseR)?-1.0f:1.0f;
        phasePrevious_[0]=phasePrevious_[1]=0.0f;
        phaseHasPrevious_[0]=phaseHasPrevious_[1]=false;
        phaseWait_[0]=phaseWait_[1]=0;
        phaseFallback_[0]=phaseFallback_[1]=false;
        ptLowFreq_.snap(ptLowFrequency(mpc::clamp(getInt(kPtLowFreq),0,3)));
        ptLowBoost_.snap(finiteClamp(get(kPtLowBoost),0,13.5f,0));
        ptLowAtten_.snap(finiteClamp(get(kPtLowAtten),0,17.5f,0));
        ptHighFreq_.snap(ptHighFrequency(mpc::clamp(getInt(kPtHighFreq),0,6)));
        ptHighBoost_.snap(finiteClamp(get(kPtHighBoost),0,18,0));
        ptBandwidth_.snap(finiteClamp(get(kPtBandwidth),0,100,50));
        ptHighAttenFreq_.snap(ptHighAttenFrequency(mpc::clamp(getInt(kPtHighAttenFreq),0,2)));
        ptHighAtten_.snap(finiteClamp(get(kPtHighAtten),0,16,0));
        invertLR_.snap(getBool(kInvertLR)?1.0f:0.0f);
        width_.snap(finiteClamp(get(kWidth),0,200,100)*0.01f);
        correlation_.snap(finiteClamp(get(kCorrelation),0,100,0)*0.01f);
        bassMonoFreq_.snap(finiteClamp(get(kBassMono),20,400,120));
        monoCompatibility_.snap(finiteClamp(static_cast<float>(getInt(kMonoCompatibility)),0,2,0));
        monoThreshold_.snap(finiteClamp(get(kMonoThreshold),0,100,50)*0.01f);
        toneWarmth_.snap(finiteClamp(get(kToneWarmth),0,100,0)*0.01f);
        toneClarity_.snap(finiteClamp(get(kToneClarity),0,100,0)*0.01f);
        velvetColor_.snap(finiteClamp(get(kVelvetColor),0,100,0)*0.01f);
        samplerTaste_.snap(finiteClamp(get(kSamplerTaste),0,100,0)*0.01f);
        samplerModel_.snap(finiteClamp(static_cast<float>(getInt(kSamplerModel)),0,3,0));
        tape_.snap(finiteClamp(get(kTape),0,100,0)*0.01f);
        imagerRotation_.snap(finiteClamp(get(kImagerRotation),-180,180,0));
        imagerCenter_.snap(finiteClamp(get(kImagerCenter),-12,12,0));
        imagerDepth_.snap(finiteClamp(get(kImagerDepth),0,100,0)*0.06f);
        imagerLowWidth_.snap(finiteClamp(get(kImagerLowWidth),0,200,100)*0.01f);
        imagerMidWidth_.snap(finiteClamp(get(kImagerMidWidth),0,200,100)*0.01f);
        imagerHighWidth_.snap(finiteClamp(get(kImagerHighWidth),0,200,100)*0.01f);
        sideLowpass_.reset(); sideMidpass_.reset();
        sideLowpass_.pass(sr_,250.0f,false); sideMidpass_.pass(sr_,2500.0f,false);
        toneCoefficientsValid_=false;
        clarityDynamics_.prepare(sr_);
        monoSafety_.snap(1.0f);
        correlationSafety_.snap(1.0f);
        monoCorrPowerL_=monoCorrPowerR_=monoCorrCross_=0.0f;
        bassMonoSideHp_.reset();
        bassMonoSideHp_.pass(sr_,bassMonoFreq_.v,true);
        for(int c=0;c<2;++c) {
            correlationDetectorHp_[c].reset();
            correlationDetectorHp_[c].pass(sr_,bassMonoFreq_.v,true);
        }
        corrPowerL_=corrPowerR_=corrCross_=0.0f;
        widthPowerL_=widthPowerR_=widthCross_=0.0f;
        hpFreq_.snap(finiteClamp(get(kHpFreq),20,1000,20));
        lpFreq_.snap(finiteClamp(get(kLpFreq),1000,22000,22000));
        for(int i=0;i<16;++i) graphicEqGain_[i].snap(finiteClamp(get(kGraphicEq01+i),-12.0f,12.0f,0.0f));
        csHpEnable_.snap(getBool(kCsHpEnable)?1.0f:0.0f);
        csHpFreq_.snap(finiteClamp(get(kCsHpFreq),20,11000,20));
        csLpEnable_.snap(getBool(kCsLpEnable)?1.0f:0.0f);
        csLpFreq_.snap(finiteClamp(get(kCsLpFreq),20,22000,22000));
        csHpOrderFade_.snap(1.0f); csLpOrderFade_.snap(1.0f);
    }
    void process(mpc::ProcessContext& ctx) override {
        const int n=ctx.numFrames>0?ctx.numFrames:0; // Process the full host callback; DSP work remains chunked to 64 frames.
        if(ctx.outputs==nullptr||ctx.numOutputs<1||ctx.outputs[0]==nullptr) return;
        // Per-sample controls use a 10 ms one-pole time constant; block-rate
        // controls are advanced in bounded 64-frame chunks below so their glide
        // does not depend on the host's variable callback size.
        const float sampleSmooth=1.0f-std::exp(-1.0f/(0.010f*std::fmax(sr_,1.0f)));
        const float consoleTarget=finiteClamp(get(kConsoleFader),0,1,0.772f);
        const float consoleSmoothing=1.0f-std::exp(-1.0f/(0.0015f*std::fmax(sr_,1.0f)));
        const float preampGain=db(finiteClamp(get(kPreamp),-18,18,0));
        const float outGain=db(finiteClamp(get(kOutput),-24,24,0));
        const float gateAtk=coeff(get(kGateAttack),sr_), gateRel=coeff(get(kGateRelease),sr_);
        const int gateHoldSamples=mpc::clamp(static_cast<int>(std::lround(finiteClamp(get(kGateHold),0.0f,250.0f,40.0f)*0.001f*sr_)),0,static_cast<int>(sr_*0.25f));
        const float compAtk=coeff(get(kCompAttack),sr_), compRel=coeff(get(kCompRelease),sr_);
        // A fast, fixed detector makes threshold decisions stable; user timing
        // controls shape the audible gain envelope independently.
        const float gateDetectAtk=coeff(1.0f,sr_), gateDetectRel=coeff(5.0f,sr_);
        // Fixed RMS averaging suppresses waveform ripple before the user timing envelope.
        const float compRmsPowerAlpha=1.0f-coeff(10.0f,sr_);
        const float cmix=finiteClamp(get(kCircuitMix)*0.01f,0,1,0);
        const float samplerTasteTarget=finiteClamp(get(kSamplerTaste),0,100,0)*0.01f;
        const float tapeTarget=finiteClamp(get(kTape),0,100,0)*0.01f;
        const bool monoInputBus=ctx.numInputs<2 || ctx.inputs==nullptr || ctx.inputs[1]==nullptr;
        const float doublerEngage=1.0f-std::exp(-1.0f/(0.010f*std::fmax(sr_,1.0f)));
        const float doublerRelease=1.0f-std::exp(-1.0f/(0.080f*std::fmax(sr_,1.0f)));

        const bool phaseTargetL=getBool(kPhaseL), phaseTargetR=getBool(kPhaseR);
        const float hpTarget=finiteClamp(get(kHpFreq),20,1000,20);
        const float lpTarget=finiteClamp(get(kLpFreq),1000,22000,22000);
        const float csHpTarget=finiteClamp(get(kCsHpFreq),20,11000,20);
        const float csLpTarget=finiteClamp(get(kCsLpFreq),20,22000,22000);
        const int csHpOrder=mpc::clamp(getInt(kCsHpOrder)+1,1,6);
        const int csLpOrder=mpc::clamp(getInt(kCsLpOrder)+1,1,6);
        const float correlationAlpha=1.0f-std::exp(-1.0f/(0.050f*sr_));
        // Width protection measures the same full-band signal that Width will
        // expand. The separate HP correlation detector above remains frequency-aware.
        const float widthCovarianceAlpha=1.0f-std::exp(-1.0f/(0.050f*sr_));
        const float imagerSafetyPowerAlpha=widthCovarianceAlpha;
        const float monoCorrelationAlpha=1.0f-std::exp(-1.0f/(0.020f*sr_));
        // Smooth the Side-gain target so the soft knee cannot flutter with programme correlation.
        const float correlationEngage=1.0f-std::exp(-1.0f/(0.008f*sr_));
        const float correlationRelease=1.0f-std::exp(-1.0f/(0.120f*sr_));
        // Dedicated faster Mono Compatibility estimator; its coefficient is declared above.
        // Engage mono protection in 5 ms; restore stereo width over 100 ms.
        // The asymmetric release prevents rapid image pumping around the Auto threshold.
        const float monoSafetyEngage=1.0f-std::exp(-1.0f/(0.005f*sr_));
        const float monoSafetyRelease=1.0f-std::exp(-1.0f/(0.100f*sr_));
        // The shared HP/LP section uses the same 10 ms logarithmic glide and
        // 64-frame coefficient cadence in both Stratt plugins.
        for(int blockStart=0;blockStart<n;blockStart+=64) {
            const int blockFrames=mpc::clamp(n-blockStart,1,64);
            const float filterSmooth=1.0f-std::exp(-static_cast<float>(blockFrames)/(0.010f*std::fmax(sr_,1.0f)));
            const bool stereoDoublerEnabled=getBool(kStereoDoubler);
            // Reuse the smoothed full-band covariance at the existing 64-frame
            // control cadence; do not add another square-root calculation per sample.
            const float fullBandRho=stratt::dsp::normalizedCorrelation(
                widthCross_,widthPowerL_,widthPowerR_,1.0e-9f);
            const float maximumChannelPower=std::fmax(widthPowerL_,widthPowerR_);
            const float channelBalance=maximumChannelPower>1.0e-9f
                ? std::fmin(widthPowerL_,widthPowerR_)/maximumChannelPower : 0.0f;
            const bool dualMonoInput=maximumChannelPower>1.0e-9f &&
                channelBalance>0.98f && fullBandRho>0.999f;
            const float doublerTarget=(stereoDoublerEnabled && (monoInputBus||dualMonoInput))?1.0f:0.0f;
            const bool csHpOrderChanged=csHpOrderFade_.v>=0.9999f && ch_[0].csHp.order()!=csHpOrder;
            const bool csLpOrderChanged=csLpOrderFade_.v>=0.9999f && ch_[0].csLp.order()!=csLpOrder;
            const int csHpAppliedOrder=csHpOrderChanged?csHpOrder:ch_[0].csHp.order();
            const int csLpAppliedOrder=csLpOrderChanged?csLpOrder:ch_[0].csLp.order();
            // Do not restart an order crossfade while it is still active: keep the
            // current transition intact and apply the latest requested order once
            // the 10 ms transition has settled. This avoids dropping the old path
            // when rapid host automation retargets the same filter repeatedly.
            // Dynamics and Pultec controls advance on this same bounded cadence.
            // A 512-frame host callback must not collapse a 10 ms glide into one
            // near-instantaneous parameter jump.
            const float gateThreshold=db(gateThreshDb_.next(finiteClamp(get(kGateThresh),-80,0,-80),filterSmooth));
            const float gateFloor=db(-gateRangeDb_.next(finiteClamp(get(kGateRange),0,80,60),filterSmooth));
            const float compThreshold=db(compThreshDb_.next(finiteClamp(get(kCompThresh),-40,0,0),filterSmooth));
            const float ratio=compRatio_.next(finiteClamp(get(kCompRatio),1,20,2),filterSmooth);
            const float compDetectorMode=compDetectorMode_.next(finiteClamp(static_cast<float>(getInt(kCompDetector)),0,1,0),filterSmooth);
            const float makeup=db(compMakeupDb_.next(finiteClamp(get(kCompMakeup),0,24,0),filterSmooth));
            const float drive=drive_.next(finiteClamp(get(kDrive)*0.01f,0,1,0),filterSmooth);
            const float driveModel=driveModel_.next(finiteClamp(static_cast<float>(getInt(kDriveModel)),0,5,0),filterSmooth);
            const float driveBassProtect=driveBassProtect_.next(finiteClamp(get(kDriveBassProtect)*0.01f,0,1,0),filterSmooth);
            const float midDriveWeight=finiteClamp(1.0f-std::fabs(driveModel-3.0f),0.0f,1.0f,0.0f);
            const float samplerModel=samplerModel_.next(finiteClamp(static_cast<float>(getInt(kSamplerModel)),0,3,0),filterSmooth);
            const float ptLfF=smoothLog(ptLowFreq_.v,ptLowFrequency(getInt(kPtLowFreq)),filterSmooth); ptLowFreq_.snap(ptLfF);
            const float ptLfBoost=ptLowBoost_.next(finiteClamp(get(kPtLowBoost),0,13.5f,0),filterSmooth);
            const float ptLfAtten=ptLowAtten_.next(finiteClamp(get(kPtLowAtten),0,17.5f,0),filterSmooth);
            const float ptHfF=smoothLog(ptHighFreq_.v,ptHighFrequency(getInt(kPtHighFreq)),filterSmooth); ptHighFreq_.snap(ptHfF);
            const float ptHfBoost=ptHighBoost_.next(finiteClamp(get(kPtHighBoost),0,18,0),filterSmooth);
            const float ptBandwidth=ptBandwidth_.next(finiteClamp(get(kPtBandwidth),0,100,50),filterSmooth);
            const float ptHfAttF=smoothLog(ptHighAttenFreq_.v,ptHighAttenFrequency(getInt(kPtHighAttenFreq)),filterSmooth); ptHighAttenFreq_.snap(ptHfAttF);
            const float ptHfAtten=ptHighAtten_.next(finiteClamp(get(kPtHighAtten),0,16,0),filterSmooth);
            const float ptLowBoostAlpha=onePoleLowpassAlpha(sr_,ptLfF);
            const float ptLowAttenAlpha=onePoleLowpassAlpha(sr_,ptLfF*1.41421356f);
            const float ptHighAttenAlpha=nyquistSafeLowpassAlpha(sr_,ptHfAttF);
            const float ptLowBoostGain=db(ptLfBoost), ptLowAttenGain=db(-ptLfAtten), ptHighAttenGain=db(-ptHfAtten);
            // Pulse Techniques describes the LF boost/cut interaction dip about one decade above the selected CPS corner.
            // Keep the measured shelf split (sqrt(2)) and place the fitted interaction contour at that documented decade; no control or state mapping changes.
            const float ptInteractionDb=(ptLfBoost>0 && ptLfAtten>0)?5.0f*(1.0f-std::exp(-std::fmin(ptLfBoost,ptLfAtten)/5.0f)):0.0f;
            const float ptHfQ=1.60f-1.15f*(ptBandwidth*0.01f);
            for(int c=0;c<2;++c) {
                ch_[c].ptHighBoost.resonantBoost(sr_,ptHfF,ptHfQ,ptHfBoost*(0.5f+0.5f*(1.0f-ptBandwidth*0.01f)));
                ch_[c].ptLfInteraction.bell(sr_,finiteClamp(ptLfF*10.0f,100.0f,sr_*0.45f,1000.0f),0.70f,-ptInteractionDb);
            }
            // Refresh stereo-image controls every 64 frames, not once per host callback.
            // This keeps pan, width and M/S inversion automation smooth at large block sizes.
            const float inL=panL_.next(finiteClamp(get(kPanL)*0.01f,-1,1,-1),filterSmooth);
            const float inR=panR_.next(finiteClamp(get(kPanR)*0.01f,-1,1,1),filterSmooth);
            const float ilL=panL(inL), ilR=panR(inL), irL=panL(inR), irR=panR(inR);
            const float op=outPan_.next(finiteClamp(get(kOutPan)*0.01f,-1,1,0),filterSmooth);
            const float oL=op>0?std::cos(op*kHalfPi*0.5f):1.0f;
            const float oR=op<0?std::cos(-op*kHalfPi*0.5f):1.0f;
            const float invertLR=invertLR_.next(getBool(kInvertLR)?1.0f:0.0f,filterSmooth);
            const float swapSideGain=std::cos(invertLR*kPi);
            const float width=width_.next(finiteClamp(get(kWidth),0,200,100)*0.01f,filterSmooth);
            const float rotation=imagerRotation_.next(finiteClamp(get(kImagerRotation),-180,180,0),filterSmooth)*(kPi/180.0f);
            const float rotationCos=std::cos(rotation), rotationSin=std::sin(rotation);
            const float centerGain=db(imagerCenter_.next(finiteClamp(get(kImagerCenter),-12,12,0),filterSmooth));
            const float depthGain=db(imagerDepth_.next(finiteClamp(get(kImagerDepth),0,100,0)*0.06f,filterSmooth));
            const float lowWidth=imagerLowWidth_.next(finiteClamp(get(kImagerLowWidth),0,200,100)*0.01f,filterSmooth);
            const float midWidth=imagerMidWidth_.next(finiteClamp(get(kImagerMidWidth),0,200,100)*0.01f,filterSmooth);
            const float highWidth=imagerHighWidth_.next(finiteClamp(get(kImagerHighWidth),0,200,100)*0.01f,filterSmooth);
            // Calculate the covariance ceiling once per 64-frame chunk; the
            // correlation detector itself continues to update sample-by-sample.
            // A cold/quiet detector cannot authorize expansion. Narrowing remains
            // available immediately; expansion waits for valid broadband energy.
            const float safeWidth=width<=1.0f?width:
                ((widthPowerL_>1.0e-9f && widthPowerR_>1.0e-9f)
                    ? stratt::dsp::monoSafeWidthGain(
                        width,widthPowerL_,widthPowerR_,widthCross_,1.0e-9f)
                    : 1.0f);
            const float correlation=correlation_.next(finiteClamp(get(kCorrelation),0,100,0)*0.01f,filterSmooth);
            const float monoMode=monoCompatibility_.next(finiteClamp(static_cast<float>(getInt(kMonoCompatibility)),0,2,0),filterSmooth);
            const float monoThreshold=monoThreshold_.next(finiteClamp(get(kMonoThreshold),0,100,50)*0.01f,filterSmooth);
            const float bassFreq=smoothLog(bassMonoFreq_.v,finiteClamp(get(kBassMono),20,400,120),filterSmooth);
            bassMonoFreq_.snap(bassFreq);
            bassMonoSideHp_.pass(sr_,bassFreq,true);
            // Correlation is measured above the Bass Mono crossover. Low-frequency
            // Side is already controlled by the dedicated bass fold-down, so a
            // low-band phase anomaly must not collapse otherwise healthy upper width.
            for(int c=0;c<2;++c) correlationDetectorHp_[c].pass(sr_,bassFreq,true);
            float graphicEqGains[16];
            float graphicEqQValues[16];
            // Warmth adds restrained low-body and softens the top; Clarity trims
            // low-mid masking while adding a broad presence lift. Both are neutral at 0.
            const float warmth=toneWarmth_.next(finiteClamp(get(kToneWarmth),0,100,0)*0.01f,filterSmooth);
            const float clarity=toneClarity_.next(finiteClamp(get(kToneClarity),0,100,0)*0.01f,filterSmooth);
            const float velvetColor=velvetColor_.next(finiteClamp(get(kVelvetColor),0,100,0)*0.01f,filterSmooth);
            // Tone coloration coefficients depend only on the smoothed controls and
            // sample rate. Rebuild them only when a control actually moves; keep the
            // per-channel filter memories untouched between coefficient updates.
            const bool toneCoefficientsChanged=!toneCoefficientsValid_ ||
                warmth!=toneWarmthCached_ || clarity!=toneClarityCached_;
            if(toneCoefficientsChanged) {
                for(int c=0;c<2;++c) {
                    ch_[c].toneWarmthLow.shelf(sr_,180.0f,1.5f*warmth,false);
                    ch_[c].toneWarmthHigh.shelf(sr_,10000.0f,-1.25f*warmth,true);
                    ch_[c].toneClarityLow.bell(sr_,280.0f,0.75f,-1.5f*clarity);
                    ch_[c].toneClarityPresence.bell(sr_,3200.0f,0.80f,1.75f*clarity);
                    ch_[c].driveToneWarmthLow.shelf(sr_,180.0f,1.5f*warmth,false);
                    ch_[c].driveToneWarmthHigh.shelf(sr_,10000.0f,-1.25f*warmth,true);
                    ch_[c].driveToneClarityLow.bell(sr_,280.0f,0.75f,-1.5f*clarity);
                    ch_[c].driveToneClarityPresence.bell(sr_,3200.0f,0.80f,1.75f*clarity);
                }
                toneWarmthCached_=warmth;
                toneClarityCached_=clarity;
                toneCoefficientsValid_=true;
            }
            for(int band=0;band<16;++band) {
                const float nominalFrequency=kGraphicEqFrequencies[band];
                const float bandFrequency=finiteClamp(nominalFrequency,10.0f,sr_*0.49f,1000.0f);
                const float smoothedGraphicGain=graphicEqGain_[band].next(finiteClamp(get(kGraphicEq01+band),-12.0f,12.0f,0.0f),filterSmooth);
                // Keep saved values, but do not collapse unavailable upper bands onto
                // the same Nyquist-clamped centre at low sample rates.
                graphicEqGains[band]=nominalFrequency<=sr_*0.49f?smoothedGraphicGain:0.0f;
                if(graphicEqGains[band]==0.0f) graphicEqQValues[band]=0.70710678f;
                else {
                    const float bandwidth=graphicEqBandwidth(graphicEqGains[band],band,sr_,bandFrequency);
                    graphicEqQValues[band]=graphicEqQ(sr_,bandFrequency,bandwidth);
                }
            }
            const float hp=smoothLog(hpFreq_.v,hpTarget,filterSmooth); hpFreq_.snap(hp);
            const float lp=smoothLog(lpFreq_.v,lpTarget,filterSmooth); lpFreq_.snap(lp);
            const float csHp=smoothLog(csHpFreq_.v,csHpTarget,filterSmooth); csHpFreq_.snap(csHp);
            const float csLp=smoothLog(csLpFreq_.v,csLpTarget,filterSmooth); csLpFreq_.snap(csLp);
            for(int c=0;c<2;++c) {
                ch_[c].hp.setCutoff(sr_,hp); ch_[c].lp.setCutoff(sr_,lp);
                for(int band=0;band<16;++band) ch_[c].graphic[band].bell(sr_,kGraphicEqFrequencies[band],graphicEqQValues[band],graphicEqGains[band]);
                if(csHpOrderChanged) ch_[c].csHpOld=ch_[c].csHp;
                if(csLpOrderChanged) ch_[c].csLpOld=ch_[c].csLp;
                ch_[c].csHp.set(sr_,csHp,csHpAppliedOrder); ch_[c].csLp.set(sr_,csLp,csLpAppliedOrder);
                // Keep the outgoing filter's cutoff live during the order crossfade.
                // set() redesigns coefficients without clearing its recursive history.
                if((csHpOrderChanged || csHpOrderFade_.v<0.9999f) && ch_[c].csHpOld.order()>=1)
                    ch_[c].csHpOld.set(sr_,csHp,ch_[c].csHpOld.order());
                if((csLpOrderChanged || csLpOrderFade_.v<0.9999f) && ch_[c].csLpOld.order()>=1)
                    ch_[c].csLpOld.set(sr_,csLp,ch_[c].csLpOld.order());
            }
            if(csHpOrderChanged) csHpOrderFade_.snap(0.0f);
            if(csLpOrderChanged) csLpOrderFade_.snap(0.0f);
            // The previous 64-frame window sets a bounded target for the
            // combined three-band Side signal. The sample loop updates the
            // power estimates from the actual recombined signal.
            const float imagerBandSafetyTarget=stratt::dsp::imagerBandSafetyGain(
                imagerMidPower_,imagerNeutralSidePower_,imagerProcessedSidePower_,1.0e-9f);
            const bool csHpEnabledTarget=getBool(kCsHpEnable);
            const bool csLpEnabledTarget=getBool(kCsLpEnable);
            const int blockEnd=blockStart+blockFrames;
            for(int i=blockStart;i<blockEnd;++i) {
            const float og=output_.next(outGain,sampleSmooth);
            const float pg=preamp_.next(preampGain,sampleSmooth);
            const float csHpMix=csHpEnable_.next(csHpEnabledTarget?1.0f:0.0f,sampleSmooth);
            const float csLpMix=csLpEnable_.next(csLpEnabledTarget?1.0f:0.0f,sampleSmooth);
            const float csHpOrderMix=csHpOrderFade_.next(1.0f,sampleSmooth);
            const float csLpOrderMix=csLpOrderFade_.next(1.0f,sampleSmooth);
            const float mix=circuitMix_.next(cmix,sampleSmooth);
            const float consoleFader=consoleFader_.next(consoleTarget,consoleSmoothing);
            const float l=(ctx.inputs&&ctx.numInputs>0&&ctx.inputs[0])?ctx.inputs[0][i]:0.0f;
            const float r=monoInputBus?l:((ctx.inputs&&ctx.numInputs>1&&ctx.inputs[1])?ctx.inputs[1][i]:0.0f);
            const float conditionedL=ch_[0].inputDc.process(finiteClamp(l,-16,16,0));
            const float conditionedR=ch_[1].inputDc.process(finiteClamp(r,-16,16,0));
            const float phaseL=applyPolarity(conditionedL*pg,0,phaseTargetL);
            const float phaseR=applyPolarity(conditionedR*pg,1,phaseTargetR);
            // Invert L-R in M/S before the Console Fader and input pan. Mid is
            // invariant and the Side sign transition remains smoothly click-safe.
            const float swapMid=0.5f*(phaseL+phaseR);
            const float swapSide=0.5f*(phaseL-phaseR)*swapSideGain;
            float invertL=0.0f,invertR=0.0f;
            stratt::dsp::decodeMidSide(swapMid,swapSide,invertL,invertR);
            // Input Pan L/R follows M/S inversion; Console Fader is last in the Input path.
            const float pannedL=stratt::dsp::sumProducts(invertL,ilL,invertR,irL);
            const float pannedR=stratt::dsp::sumProducts(invertL,ilR,invertR,irR);
            const float consoleL=ch_[0].console.process(pannedL,consoleFader);
            const float consoleR=ch_[1].console.process(pannedR,consoleFader);
            float xL=consoleL;
            float xR=consoleR;
            // Stereo Doubler is the first Imager operation: generate an antisymmetric
            // Side component before Rotation so every later Imager stage can process it.
            if(doublerTarget>0.0f && monoDoublerMix_.v<=1.0e-4f) stereoDoubler_.reset();
            const float doublerCoefficient=doublerTarget>monoDoublerMix_.v?doublerEngage:doublerRelease;
            const float doublerMix=monoDoublerMix_.next(doublerTarget,doublerCoefficient);
            const float doublerMid=0.5f*(xL+xR);
            const float generatedDoublerSide=(doublerTarget>0.0f || doublerMix>1.0e-4f)
                ? stereoDoubler_.process(doublerMid)*doublerMix : 0.0f;
            xL+=generatedDoublerSide;
            xR-=generatedDoublerSide;
            // Stereo rotation is an orthogonal L/R matrix; zero degrees is bit-transparent.
            if(rotation!=0.0f) {
                const float rotatedL=rotationCos*xL-rotationSin*xR;
                const float rotatedR=rotationSin*xL+rotationCos*xR;
                xL=rotatedL; xR=rotatedR;
            }
            // Bass Mono is the first stereo-image operation: retain Mid and high-pass
            // only Side, then decode before measuring the resulting correlation.
            const float bassMid=0.5f*(xL+xR);
            const float bassSide=0.5f*(xL-xR);
            const float bassMonoSide=bassMonoSideHp_.run(bassSide);
            stratt::dsp::decodeMidSide(bassMid,bassMonoSide,xL,xR);
            // Full-band covariance follows the actual post-Bass-Mono programme.
            // Width acts on this complete signal, so a high-passed-only estimate
            // could miss residual low-frequency Side and permit unsafe expansion.
            widthPowerL_+=widthCovarianceAlpha*(xL*xL-widthPowerL_);
            widthPowerR_+=widthCovarianceAlpha*(xR*xR-widthPowerR_);
            widthCross_+=widthCovarianceAlpha*(xL*xR-widthCross_);
            // Correlation is measured after Bass Mono and above its crossover so
            // low-frequency anti-phase content cannot narrow healthy upper width.
            const float corrL=correlationDetectorHp_[0].run(xL);
            const float corrR=correlationDetectorHp_[1].run(xR);
            corrPowerL_+=correlationAlpha*(corrL*corrL-corrPowerL_);
            corrPowerR_+=correlationAlpha*(corrR*corrR-corrPowerR_);
            corrCross_+=correlationAlpha*(corrL*corrR-corrCross_);
            const float rho=stratt::dsp::normalizedCorrelation(
                corrCross_,corrPowerL_,corrPowerR_,1.0e-9f);
            const float correlationTarget=stratt::dsp::correlationSideGain(rho,correlation);
            const float correlationSafety=stratt::dsp::smoothMonoSideGain(
                correlationSafety_.v,correlationTarget,correlationEngage,correlationRelease);
            correlationSafety_.snap(correlationSafety);
            // Keep the dedicated 20 ms Mono Compatibility estimator separate from
            // the 50 ms general Correlation control, using post-Bass-Mono audio.
            monoCorrPowerL_+=monoCorrelationAlpha*(corrL*corrL-monoCorrPowerL_);
            monoCorrPowerR_+=monoCorrelationAlpha*(corrR*corrR-monoCorrPowerR_);
            monoCorrCross_+=monoCorrelationAlpha*(corrL*corrR-monoCorrCross_);
            const bool monoCorrActive=monoCorrPowerL_>1.0e-9f && monoCorrPowerR_>1.0e-9f;
            const float monoRho=stratt::dsp::normalizedCorrelation(
                monoCorrCross_,monoCorrPowerL_,monoCorrPowerR_,1.0e-9f);
            const float monoSafetyTarget=stratt::dsp::monoCompatibilityTarget(
                monoMode,monoRho,monoCorrActive,monoThreshold);
            const float monoSafety=stratt::dsp::smoothMonoSideGain(
                monoSafety_.v,monoSafetyTarget,monoSafetyEngage,monoSafetyRelease);
            monoSafety_.snap(monoSafety);
            // Correlation safety -> Mono Compatibility -> Width on the live Side.
            const float imageMid=0.5f*(xL+xR);
            const float imageSide=0.5f*(xL-xR);
            // Auto and Full split their requested Side attenuation around the
            // channel-local nonlinear stages. This preserves the requested total
            // gain on a linear path and also constrains Side regenerated by colour.
            const float monoStageGain=stratt::dsp::monoCompatibilityStageGain(
                monoMode,monoSafety);
            // Doubler Side is already part of imageSide: it entered before Rotation,
            // so Bass Mono, Correlation, Mono Compatibility and Width all process it.
            const float shapedSide=imageSide*correlationSafety*monoStageGain*safeWidth;
            // Exact residual reconstruction splits Side into LOW (<250 Hz), MID (250 Hz–2.5 kHz) and HIGH (>2.5 kHz); unity gains sum back to the original Side with no crossover gap.
            const float lowSide=sideLowpass_.run(shapedSide);
            const float residualSide=shapedSide-lowSide;
            const float midSide=sideMidpass_.run(residualSide);
            const float highSide=residualSide-midSide;
            // All three bands share the same covariance ceiling. Compute its
            // square root once, then clamp each requested width independently.
            // This preserves the per-sample safety response while removing two
            // redundant double-precision square roots per stereo frame; the shared
            // ceiling is algebraically identical for all three requested widths.
            const float safeBandMaximum=(widthPowerL_<=1.0e-9f||widthPowerR_<=1.0e-9f)
                ?1.0f:stratt::dsp::monoSafeWidthGain(2.0f,widthPowerL_,widthPowerR_,widthCross_,1.0e-9f);
            const float safeLowWidth=std::fmin(lowWidth,safeBandMaximum);
            const float safeMidWidth=std::fmin(midWidth,safeBandMaximum);
            const float safeHighWidth=std::fmin(highWidth,safeBandMaximum);
            const float bandShapedSide=(lowSide*safeLowWidth+midSide*safeMidWidth+highSide*safeHighWidth)*depthGain;
            const float safetyMid=imageMid*centerGain;
            const float neutralSide=shapedSide*depthGain;
            const float midPowerSample=safetyMid*safetyMid;
            const float neutralSidePowerSample=neutralSide*neutralSide;
            const float processedSidePowerSample=bandShapedSide*bandShapedSide;
            imagerMidPower_+=imagerSafetyPowerAlpha*(finiteClamp(midPowerSample,0.0f,1.0e12f,0.0f)-imagerMidPower_);
            imagerNeutralSidePower_+=imagerSafetyPowerAlpha*(finiteClamp(neutralSidePowerSample,0.0f,1.0e12f,0.0f)-imagerNeutralSidePower_);
            imagerProcessedSidePower_+=imagerSafetyPowerAlpha*(finiteClamp(processedSidePowerSample,0.0f,1.0e12f,0.0f)-imagerProcessedSidePower_);
            const float safetyCoefficient=imagerBandSafetyTarget<imagerBandSafety_.v?monoSafetyEngage:monoSafetyRelease;
            const float bandSafety=imagerBandSafety_.next(imagerBandSafetyTarget,safetyCoefficient);
            stratt::dsp::decodeMidSide(safetyMid,bandShapedSide*bandSafety,xL,xR);
            float *samples[2]={&xL,&xR};
            // Clean filtering and EQ precede the linked dynamics detector.
            for(int ch=0;ch<2;++ch) {
                Channel &s=ch_[ch]; float x=*samples[ch];
                x=s.hp.process(x); x=s.lp.process(x);
                float csHpWet=s.csHp.process(x);
                if(csHpOrderMix<0.9999f) {
                    const float old=s.csHpOld.process(x);
                    csHpWet=stratt::dsp::linearBlend(old,csHpWet,csHpOrderMix);
                }
                x = stratt::dsp::linearBlend(x,csHpWet,csHpMix);
                float csLpWet=s.csLp.process(x);
                if(csLpOrderMix<0.9999f) {
                    const float old=s.csLpOld.process(x);
                    csLpWet=stratt::dsp::linearBlend(old,csLpWet,csLpOrderMix);
                }
                x = stratt::dsp::linearBlend(x,csLpWet,csLpMix);
                s.ptLowBoostState+=ptLowBoostAlpha*(x-s.ptLowBoostState); x+=(ptLowBoostGain-1.0f)*s.ptLowBoostState;
                s.ptLowAttenState+=ptLowAttenAlpha*(x-s.ptLowAttenState); x+=(ptLowAttenGain-1.0f)*s.ptLowAttenState;
                x=s.ptLfInteraction.run(x); x=s.ptHighBoost.run(x);
                s.ptHighAttenState+=ptHighAttenAlpha*(x-s.ptHighAttenState); x=s.ptHighAttenState+ptHighAttenGain*(x-s.ptHighAttenState);
                for(int band=0;band<16;++band) x=s.graphic[band].run(x);
                *samples[ch]=x;
            }
            // One linked-stereo dynamics detector/gain computer: both channels
            // receive exactly the same gain reduction and gate envelope.
            // Gate and compressor detectors follow the actual post-filter / post-EQ programme signal.
            const float compL=finiteClamp(std::fabs(*samples[0]),0.0f,16.0f,0.0f);
            const float compR=finiteClamp(std::fabs(*samples[1]),0.0f,16.0f,0.0f);
            const float peak=std::fmax(compL,compR);
            const float peakCoef=peak>detector_?compAtk:compRel;
            detector_=peakCoef*detector_+(1.0f-peakCoef)*peak;
            // Keep a parallel stereo-linked power envelope available so Peak/RMS
            // mode automation never has to reset or abruptly re-prime detector state.
            // Max-channel power preserves threshold calibration for hard-panned sources.
            const float instantPower=std::fmax(compL*compL,compR*compR);
            compRmsDetector_=stratt::dsp::flushDenormal(
                compRmsDetector_+compRmsPowerAlpha*(instantPower-compRmsDetector_));
            const float rmsLevel=std::sqrt(std::fmax(compRmsDetector_,0.0f));
            const float rmsEnvelopeCoef=rmsLevel>compRmsEnvelope_?compAtk:compRel;
            compRmsEnvelope_=stratt::dsp::flushDenormal(
                rmsEnvelopeCoef*compRmsEnvelope_+(1.0f-rmsEnvelopeCoef)*rmsLevel);
            const float detectorLevel=compDetectorMode>=0.5f?compRmsEnvelope_:detector_;
            const float over=detectorLevel/std::fmax(compThreshold,1.0e-9f);
            // Soft-knee compressor law from the precomputed amplitude-domain transfer table.
            // The fourth-power grid resolves the knee accurately and keeps the
            // ratio law valid up to 8,388,608x threshold (about +138.5 dB).
            const float normalizedOver=finiteClamp((over-kCompCurveMinOver)/(kCompCurveMaxOver-kCompCurveMinOver),0.0f,1.0f,0.0f);
            const float curvePos=std::sqrt(std::sqrt(normalizedOver))*static_cast<float>(kCompCurveIntervals);
            const int curveIndex=static_cast<int>(curvePos);
            const float curveFrac=curvePos-static_cast<float>(curveIndex);
            const float baseReductionDb=compReductionCurveDb_[curveIndex]+
                (compReductionCurveDb_[curveIndex<kCompCurveIntervals?curveIndex+1:kCompCurveIntervals]-
                 compReductionCurveDb_[curveIndex])*curveFrac;
            const float reductionDb=finiteClamp(baseReductionDb*(1.0f-1.0f/ratio),0.0f,kCompGainDbMax,0.0f);
            const float gainPosition=reductionDb*(1.0f/kCompGainDbStep);
            const int gainIndex=mpc::clamp(static_cast<int>(gainPosition),0,kCompGainDbIntervals);
            const float gainFraction=gainPosition-static_cast<float>(gainIndex);
            const float targetComp=compGainDbTable_[gainIndex]+
                (compGainDbTable_[gainIndex<kCompGainDbIntervals?gainIndex+1:kCompGainDbIntervals]-
                 compGainDbTable_[gainIndex])*gainFraction;
            // The compressor envelope already supplies the specified attack/release.
            // Applying a second identical smoother to gain would double its timing.
            compGain_=targetComp;
            // Independent stereo-linked RMS gate detector. Squared amplitude
            // removes sensitivity to waveform zero-crossings; maximum channel
            // energy keeps threshold response stable when a source is panned.
            // Bound samples before squaring to avoid overflow on malformed audio.
            const float gateL=finiteClamp(std::fabs(*samples[0]),0.0f,16.0f,0.0f);
            const float gateR=finiteClamp(std::fabs(*samples[1]),0.0f,16.0f,0.0f);
            const float gateInstantPower=std::fmax(gateL*gateL,gateR*gateR);
            const float gateDetectCoef=gateInstantPower>gateDetector_?gateDetectAtk:gateDetectRel;
            gateDetector_=stratt::dsp::flushDenormal(gateDetectCoef*gateDetector_+
                (1.0f-gateDetectCoef)*gateInstantPower);
            const float gateThresholdPower=gateThreshold*gateThreshold;
            // 3 dB amplitude hysteresis equals 6 dB in the power domain.
            const float gateClosePower=gateThresholdPower*db(-6.0f);
            if(gateDetector_>gateThresholdPower) {
                gateOpen_=true;
                gateHoldRemaining_=gateHoldSamples;
            } else if(gateOpen_ && gateDetector_<gateClosePower) {
                if(gateHoldRemaining_>0) --gateHoldRemaining_;
                else gateOpen_=false;
            }
            const float gateTarget=gateOpen_?1.0f:gateFloor;
            gateGain_=gateGainStep(gateGain_,gateTarget,gateAtk,gateRel);
            for(int ch=0;ch<2;++ch) {
                const float gated=*samples[ch]*gateGain_;
                const float compressed=gated*compGain_*makeup;
                // Serial channel-strip compression: no dry/parallel blend.
                *samples[ch]=compressed;
                const float clean=*samples[ch];
                // Drive Bass is a 140 Hz one-pole split: low energy is rejoined cleanly,
                // while the nonlinear stage sees progressively less sub/bass as protection rises.
                Channel &tone=ch_[ch];
                tone.driveBassLowState=stratt::dsp::flushDenormal(tone.driveBassLowState+
                    driveBassAlpha_*(clean-tone.driveBassLowState));
                const float protectedLow=tone.driveBassLowState*driveBassProtect;
                // Drive -> Warmth -> Clarity -> Circuit Mix. Keep parallel dry and
                // driven tone paths so Circuit Mix=0 preserves independent tone
                // controls while the blend remains after both tone stages.
                float driven=clean;
                if(mix>0.0f && drive>0.0f) {
                    float driveInput=clean-protectedLow;
                    if(midDriveWeight>0.0f) {
                        const float midBand=tone.driveMidLp.run(tone.driveMidHp.run(driveInput));
                        driveInput=stratt::dsp::linearBlend(driveInput,midBand,midDriveWeight);
                    } else { tone.driveMidHp.reset(); tone.driveMidLp.reset(); }
                    driven=tone.circuit.process(driveInput,drive,driveModel)+protectedLow;
                } else { tone.circuit.reset(); tone.driveMidHp.reset(); tone.driveMidLp.reset(); }
                float cleanTone=clean;
                cleanTone=tone.toneWarmthLow.run(cleanTone);
                cleanTone=tone.toneWarmthHigh.run(cleanTone);
                cleanTone=tone.toneClarityLow.run(cleanTone);
                cleanTone=tone.toneClarityPresence.run(cleanTone);
                float driveTone=driven;
                driveTone=tone.driveToneWarmthLow.run(driveTone);
                driveTone=tone.driveToneWarmthHigh.run(driveTone);
                driveTone=tone.driveToneClarityLow.run(driveTone);
                driveTone=tone.driveToneClarityPresence.run(driveTone);
                *samples[ch]=stratt::dsp::linearBlend(cleanTone,driveTone,mix);
            }
            // Adaptive Clarity is stereo-linked: the louder 3.2 kHz band controls
            // equal attenuation in both channels, preventing image movement.
            clarityDynamics_.process(*samples[0],*samples[1],clarity);
            const float samplerTaste=samplerTaste_.next(samplerTasteTarget,sampleSmooth);
            const float tapeAmount=tape_.next(tapeTarget,sampleSmooth);
            for(int ch=0;ch<2;++ch) {
                *samples[ch]=ch_[ch].samplerTaste.process(*samples[ch],samplerTaste,samplerModel);
                *samples[ch]=ch_[ch].tape.process(*samples[ch],tapeAmount);
                // The permanent low-level ADAA Valve follows Sampler Taste. Its transfer
                // remains unchanged; this insertion only adds the optional
                // converter-style colour immediately ahead of that stage.
                *samples[ch]=ch_[ch].tubeStage(*samples[ch],valveDcCoef_,tubeHfAlpha_);
                *samples[ch]=ch_[ch].velvetStage(*samples[ch],velvetColor,velvetHfAlpha_,valveDcCoef_);
            }
            // Rebuild L/R from the processed audio channels before output balance.
            xL=*samples[0];
            xR=*samples[1];
            // Output balance and independent channel-local colour histories can
            // regenerate Side after the Imager. Apply the second half of Auto/Full
            // protection here, without changing Mid or adding another detector.
            xL*=oL;
            xR*=oR;
            if(monoMode>=0.5f) {
                stratt::dsp::applyMonoSideGain(xL,xR,monoStageGain);
            }
            // The final master Output gain follows the mono-safe output balance.
            float outputL=0.0f,outputR=0.0f;
            if(ctx.numOutputs==1) {
                outputL=stratt::dsp::finiteAudioOutput(stratt::dsp::monoFoldDown(xL,xR)*og);
                ctx.outputs[0][i]=outputL;
            } else {
                outputL=ctx.outputs[0]?stratt::dsp::finiteAudioOutput(xL*og):0.0f;
                outputR=ctx.outputs[1]?stratt::dsp::finiteAudioOutput(xR*og):0.0f;
                if(ctx.outputs[0]) ctx.outputs[0][i]=outputL;
                if(ctx.outputs[1]) ctx.outputs[1][i]=outputR;
                for(int c=2;c<ctx.numOutputs;++c) if(ctx.outputs[c]) ctx.outputs[c][i]=0.0f;
            }
            // Fixed-cost meters observe the final post-output signal. They publish
            // atomically; formatting and host notifications remain on the worker.
            truePeakMeter_.process(outputL,outputR);
            loudnessMeter_.process(outputL,outputR);
            }
            // Publish once per 64-frame UI refresh, never inside the per-sample loop.
            // This is compressor-only reduction; gate attenuation and makeup are excluded.
            // Publish linear compressor gain only; all logarithms and host/UI
            // notifications run on the 30 Hz worker, never on the audio thread.
            compGainOut_.store(compGain_,std::memory_order_relaxed);
        }
    }
private:
    void buildCompressorTables() {
        // prepare() runs before audio starts. The transfer no longer depends
        // on ratio, so ratio automation performs no table rebuild or pow/log work.
        for(int i=0;i<=kCompCurveIntervals;++i) {
            const float position=static_cast<float>(i)*(1.0f/static_cast<float>(kCompCurveIntervals));
            const float position2=position*position;
            const float over=kCompCurveMinOver+(kCompCurveMaxOver-kCompCurveMinOver)*position2*position2;
            compReductionCurveDb_[i]=compressorReductionDbFromOver(over);
        }
        for(int i=0;i<=kCompGainDbIntervals;++i)
            compGainDbTable_[i]=db(-static_cast<float>(i)*kCompGainDbStep);
    }
    void startMeterThread() {
        if(meterThread_.joinable()) return;
        stopMeter_.store(false,std::memory_order_release);
        try {
            meterThread_=std::thread([this] { meterLoop(); });
        } catch(...) {
            // Meter creation failure must never prevent audio processing.
            stopMeter_.store(true,std::memory_order_release);
        }
    }
    void meterLoop() {
        int lastTenths=-1,lastPeakTenths=-1200,lastLufsTenths=-1200;
        float peakHoldDb=-120.0f;
        std::unique_lock<std::mutex> lock(meterMutex_);
        while(!stopMeter_.load(std::memory_order_acquire)) {
            meterWake_.wait_for(lock,std::chrono::milliseconds(33),[this] {
                return stopMeter_.load(std::memory_order_acquire);
            });
            if(stopMeter_.load(std::memory_order_acquire)) break;
            loudnessMeter_.update();
            const float gain=finiteClamp(compGainOut_.load(std::memory_order_relaxed),1.0e-7f,1.0f,1.0f);
            const float reading=finiteClamp(-20.0f*std::log10(gain),0.0f,kCompGainDbMax,0.0f);
            const int tenths=mpc::clamp(static_cast<int>(std::lround(reading*10.0f)),0,1320);
            if(truePeakMeter_.consumeReset()) peakHoldDb=-120.0f;
            const float peak= truePeakMeter_.takePeak();
            if(peak>0.0f) peakHoldDb=std::max(peakHoldDb,20.0f*std::log10(peak));
            else peakHoldDb=std::max(-120.0f,peakHoldDb-0.1f);
            const int peakTenths=mpc::clamp(static_cast<int>(std::lround(peakHoldDb*10.0f)),-1200,300);
            const float integrated=loudnessMeter_.integratedLufs();
            const int lufsTenths=mpc::clamp(static_cast<int>(std::lround(integrated*10.0f)),-1200,240);
            const bool compChanged=tenths!=lastTenths;
            const bool peakChanged=peakTenths!=lastPeakTenths;
            const bool lufsChanged=lufsTenths!=lastLufsTenths;
            if(!compChanged&&!peakChanged&&!lufsChanged) continue;
            lastTenths=tenths; lastPeakTenths=peakTenths; lastLufsTenths=lufsTenths;
            lock.unlock();
            if(compChanged) { set(kCompGR,static_cast<float>(tenths)*0.1f); notifyHostParameterChanged(kCompGR); }
            if(peakChanged) { set(kTruePeak,static_cast<float>(peakTenths)*0.1f); notifyHostParameterChanged(kTruePeak); }
            if(lufsChanged) { set(kLufs,static_cast<float>(lufsTenths)*0.1f); notifyHostParameterChanged(kLufs); }
            lock.lock();
        }
    }
    static mpc::PluginInfo makeInfo() {
        mpc::PluginInfo x; x.name="StrattTrack"; x.vendor="Stratt";
        x.uniqueId=MPC_FOURCC('S','4','X','3'); x.version=1957;
        x.isInstrument=false; x.numInputs=2; x.numOutputs=2; x.tailSamples=0; return x;
    }
    float applyPolarity(float x,int channel,bool invert) {
        const float desired=invert?-1.0f:1.0f;
        if(desired!=phaseTarget_[channel]) {
            phaseTarget_[channel]=desired;
            phaseWait_[channel]=0;
            phaseFallback_[channel]=false;
        }
        if(phaseGain_[channel]!=desired) {
            // A polarity switch is discrete, not a continuously swept phase angle:
            // commit at the first zero crossing to avoid a 10 ms amplitude null.
            if(!phaseFallback_[channel]) {
                if((phaseHasPrevious_[channel] && phasePrevious_[channel]*x<=0.0f) || std::fabs(x)<1.0e-7f) {
                    phaseGain_[channel]=desired;
                    phaseWait_[channel]=0;
                } else if(++phaseWait_[channel]>=phaseWaitLimit_) {
                    // DC or near-DC material may never cross zero; use a 1 ms
                    // one-pole polarity glide as a bounded click-safe fallback.
                    phaseFallback_[channel]=true;
                }
            }
            if(phaseFallback_[channel]) {
                phaseGain_[channel]+=phaseFallbackAlpha_*(desired-phaseGain_[channel]);
                if(std::fabs(desired-phaseGain_[channel])<1.0e-4f) {
                    phaseGain_[channel]=desired;
                    phaseFallback_[channel]=false;
                    phaseWait_[channel]=0;
                }
            }
        }
        phasePrevious_[channel]=x;
        phaseHasPrevious_[channel]=true;
        return x*phaseGain_[channel];
    }
    Channel ch_[2]; float sr_=44100;
    std::atomic<float> compGainOut_{1.0f};
    stratt::dsp::TruePeakMeter truePeakMeter_;
    stratt::dsp::LoudnessMeter loudnessMeter_;
    std::atomic<bool> stopMeter_{false};
    std::mutex meterMutex_;
    std::condition_variable meterWake_;
    std::thread meterThread_;
    Smooth output_,preamp_,circuitMix_,consoleFader_;
    Smooth csHpEnable_,csHpFreq_,csLpEnable_,csLpFreq_,csHpOrderFade_,csLpOrderFade_;
    Smooth gateThreshDb_,gateRangeDb_,compThreshDb_,compRatio_,compDetectorMode_,compMakeupDb_,drive_,driveModel_,driveBassProtect_,samplerModel_;
    Smooth panL_,panR_,outPan_;
    float phaseGain_[2]={1.0f,1.0f}, phaseTarget_[2]={1.0f,1.0f}, phasePrevious_[2]={0.0f,0.0f};
    bool phaseHasPrevious_[2]={false,false};
    int phaseWait_[2]={0,0};
    bool phaseFallback_[2]={false,false};
    Smooth invertLR_,width_,correlation_,bassMonoFreq_;
    Smooth monoCompatibility_,monoThreshold_,monoSafety_,correlationSafety_;
    Smooth toneWarmth_,toneClarity_,velvetColor_,samplerTaste_,tape_;
    Smooth imagerRotation_,imagerCenter_,imagerDepth_,imagerLowWidth_,imagerMidWidth_,imagerHighWidth_,monoDoublerMix_;
    Smooth imagerBandSafety_;
    float imagerMidPower_=0.0f,imagerNeutralSidePower_=0.0f,imagerProcessedSidePower_=0.0f;
    stratt::dsp::StereoDoubler stereoDoubler_;
    Biquad sideLowpass_,sideMidpass_;
    stratt::dsp::ClarityDynamics clarityDynamics_;
    float toneWarmthCached_=0.0f,toneClarityCached_=0.0f;
    bool toneCoefficientsValid_=false;
    float monoCorrPowerL_=0.0f, monoCorrPowerR_=0.0f, monoCorrCross_=0.0f;
    Biquad bassMonoSideHp_;
    Biquad correlationDetectorHp_[2];
    float corrPowerL_=0.0f, corrPowerR_=0.0f, corrCross_=0.0f;
    float widthPowerL_=0.0f, widthPowerR_=0.0f, widthCross_=0.0f;
    Smooth hpFreq_,lpFreq_;
    Smooth graphicEqGain_[16];
    Smooth ptLowFreq_,ptLowBoost_,ptLowAtten_,ptHighFreq_,ptHighBoost_,ptBandwidth_,ptHighAttenFreq_,ptHighAtten_;
    // Linked dynamics state is separate from per-channel filter/colour state.
    float detector_=0.0f, compRmsDetector_=0.0f, compRmsEnvelope_=0.0f, gateDetector_=0.0f, gateGain_=1.0f, compGain_=1.0f;
    int gateHoldRemaining_=0;
    bool gateOpen_=true;
    float compReductionCurveDb_[kCompCurveIntervals+1]{};
    float compGainDbTable_[kCompGainDbIntervals+1]{};
    float valveDcCoef_=0.999572f;
    float tubeHfAlpha_=0.923f;
    float velvetHfAlpha_=0.85f;
    float driveBassAlpha_=0.017f;
    float phaseFallbackAlpha_=0.022420575f;
    int phaseWaitLimit_=882;
};
} // namespace
MPC_PLUGIN_ENTRY(StrattTrack)