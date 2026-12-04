// Runtime regressions for StrattTrack compressor telemetry and Warmth/Clarity audio behavior.
// SPDX-License-Identifier: MIT
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>
#include <utility>

namespace {
constexpr int kFrames = 128;
std::atomic<int> hostNotifications{0};
std::atomic<bool> hostCallbackOnAudioThread{false};
std::thread::id testMainThread;

VstIntPtr telemetryHostCallback(AEffect*, VstInt32 opcode, VstInt32 index,
                                VstIntPtr, void*, float)
{
    if(opcode==audioMasterAutomate) {
        if(index!=kCompGR || std::this_thread::get_id()==testMainThread)
            hostCallbackOnAudioThread.store(true,std::memory_order_relaxed);
        hostNotifications.fetch_add(1,std::memory_order_relaxed);
    }
    return 0;
}

bool waitForTelemetry(StrattTrack& plugin,float upperBound,float lowerBound,int timeoutMs=500)
{
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(timeoutMs);
    do {
        const float value=plugin.get(kCompGR);
        if(std::isfinite(value) && value>=lowerBound && value<=upperBound) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    } while(std::chrono::steady_clock::now()<deadline);
    return false;
}

bool waitForHostNotifications(int minimum,int timeoutMs=500)
{
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(timeoutMs);
    while(hostNotifications.load(std::memory_order_relaxed)<minimum &&
          std::chrono::steady_clock::now()<deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return hostNotifications.load(std::memory_order_relaxed)>=minimum;
}
double responseDb(const Biquad& filter, double sampleRate, double frequency)
{
    const double w = 6.28318530717958647692 * frequency / sampleRate;
    const double c1 = std::cos(w), s1 = std::sin(w);
    const double c2 = std::cos(2.0*w), s2 = std::sin(2.0*w);
    const double nr = filter.b0 + filter.b1*c1 + filter.b2*c2;
    const double ni = -filter.b1*s1 - filter.b2*s2;
    const double dr = 1.0 + filter.a1*c1 + filter.a2*c2;
    const double di = -filter.a1*s1 - filter.a2*s2;
    const double magnitude = std::sqrt((nr*nr+ni*ni)/(dr*dr+di*di));
    return 20.0*std::log10(magnitude);
}
bool nearDb(double actual, double expected, double tolerance=0.02)
{
    return std::isfinite(actual) && std::fabs(actual-expected) < tolerance;
}
void render(StrattTrack& plugin, float amplitude, int blocks, double& phase, double frequency=997.0)
{
    float inL[kFrames], inR[kFrames], outL[kFrames], outR[kFrames];
    const float* inputs[2] = {inL, inR};
    float* outputs[2] = {outL, outR};
    constexpr double twoPi = 6.28318530717958647692;
    for (int block = 0; block < blocks; ++block) {
        for (int i = 0; i < kFrames; ++i) {
            const float sample = amplitude * static_cast<float>(std::sin(phase));
            inL[i] = inR[i] = sample;
            phase += twoPi * frequency / 48000.0;
            if (phase >= twoPi) phase -= twoPi;
        }
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = outputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = kFrames;
        context.sampleRate = 48000.0;
        plugin.process(context);
        for (int i = 0; i < kFrames; ++i) {
            if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) {
                std::fprintf(stderr, "non-finite output at block %d frame %d\n", block, i);
                std::exit(1);
            }
        }
    }
}

struct ToneMeasurement {
    double dbfs;
    double maxStereoDifference;
};
ToneMeasurement measureTone(float warmth, float clarity, double sampleRate,
                            double frequency, int blockFrames, int graphicBand=-1, float graphicGain=0.0f)
{
    StrattTrack plugin;
    plugin.set(kToneWarmth, warmth);
    plugin.set(kToneClarity, clarity);
    plugin.set(kGateThresh, -80.0f);
    plugin.set(kCompThresh, 0.0f);
    plugin.set(kDrive, 0.0f);
    plugin.set(kCircuitMix, 0.0f);
    if(graphicBand>=0) plugin.set(kGraphicEq01+graphicBand,graphicGain);
    plugin.prepare(sampleRate, blockFrames);

    const int totalFrames = static_cast<int>(sampleRate);
    const int measureStart = totalFrames / 2;
    int measuredFrames = 0;
    double sumSquares = 0.0;
    double maxStereoDifference = 0.0;
    double phase = 0.0;
    constexpr double twoPi = 6.28318530717958647692;
    float inL[512], inR[512], outL[512], outR[512];
    const float* inputs[2] = {inL, inR};
    float* outputs[2] = {outL, outR};

    for (int offset = 0; offset < totalFrames;) {
        const int count = std::min(blockFrames, totalFrames-offset);
        for (int i = 0; i < count; ++i) {
            const float sample = 0.01f * static_cast<float>(std::sin(phase));
            inL[i] = inR[i] = sample;
            phase += twoPi * frequency / sampleRate;
            if (phase >= twoPi) phase -= twoPi;
        }
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = outputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = count;
        context.sampleRate = sampleRate;
        plugin.process(context);

        for (int i = 0; i < count; ++i) {
            if (!std::isfinite(outL[i]) || !std::isfinite(outR[i]) ||
                std::fabs(outL[i]) > 4.0f || std::fabs(outR[i]) > 4.0f) {
                std::fprintf(stderr, "invalid tone render: sr=%.0f f=%.1f block=%d\n",
                             sampleRate, frequency, blockFrames);
                std::exit(1);
            }
            maxStereoDifference = std::max(maxStereoDifference,
                static_cast<double>(std::fabs(outL[i]-outR[i])));
            if (offset+i >= measureStart) {
                sumSquares += static_cast<double>(outL[i])*outL[i]
                            + static_cast<double>(outR[i])*outR[i];
                ++measuredFrames;
            }
        }
        offset += count;
    }
    const double meanSquare = sumSquares / (2.0*measuredFrames);
    if (!(meanSquare > 1.0e-20) || !std::isfinite(meanSquare)) {
        std::fprintf(stderr, "tone render has no usable energy: sr=%.0f f=%.1f\n",
                     sampleRate, frequency);
        std::exit(1);
    }
    return {10.0*std::log10(meanSquare), maxStereoDifference};
}

void checkToneResponse(const char* label, double sampleRate, double frequency,
                       float warmth, float clarity, double expectedDb,
                       int blockFrames, int graphicBand=-1, float graphicGain=0.0f)
{
    const ToneMeasurement neutral = measureTone(0.0f, 0.0f, sampleRate, frequency, blockFrames, graphicBand, 0.0f);
    const ToneMeasurement shaped = measureTone(warmth, clarity, sampleRate, frequency, blockFrames, graphicBand, graphicGain);
    const double measuredDelta = shaped.dbfs-neutral.dbfs;
    if (!nearDb(measuredDelta, expectedDb, 0.22)) {
        std::fprintf(stderr,
            "%s audio response mismatch at %.0f Hz / %.0f Hz sample rate: expected %.3f dB, got %.3f dB\n",
            label, frequency, sampleRate, expectedDb, measuredDelta);
        std::exit(1);
    }
    // Post-dynamics linked processing and independent dry/wet tone memories can
    // leave a sub -90 dBFS float residual while preserving practical dual-mono symmetry.
    if (shaped.maxStereoDifference > 5.0e-5) {
        std::fprintf(stderr, "%s broke dual-mono symmetry: %.9f\n",
                     label, shaped.maxStereoDifference);
        std::exit(1);
    }
}

void checkDynamicsTransferQuality()
{
    const float ratio=4.0f;
    const float kneeLow=db(-3.0f), kneeHigh=db(3.0f);
    if(std::fabs(compressorGainFromRatio(kneeLow,ratio)-1.0f)>1.0e-6f) std::exit(1);
    const float atThresholdDb=20.0f*std::log10(compressorGainFromRatio(1.0f,ratio));
    const float upperKneeDb=20.0f*std::log10(compressorGainFromRatio(kneeHigh,ratio));
    const float aboveKneeDb=20.0f*std::log10(compressorGainFromRatio(db(12.0f),ratio));
    if(std::fabs(atThresholdDb-(-0.5625f))>0.015f ||
       std::fabs(upperKneeDb-(-2.25f))>0.02f ||
       std::fabs(aboveKneeDb-(-9.0f))>0.03f) {
        std::fprintf(stderr,"compressor soft-knee transfer mismatch\\n"); std::exit(1);
    }
    float previous=1.0f;
    for(int i=0;i<=2000;++i) {
        const float over=0.5f*std::pow(2.0f,static_cast<float>(i)/100.0f);
        const float gain=compressorGainFromRatio(over,ratio);
        if(!std::isfinite(gain)||gain>previous+1.0e-6f||gain<=0.0f) std::exit(1);
        previous=gain;
    }
    if(compressorGainFromRatio(100.0f,1.0f)!=1.0f) std::exit(1);
    const float attack=coeff(1.0f,48000.0f), release=coeff(200.0f,48000.0f);
    float opening=0.0f,closing=1.0f;
    for(int i=0;i<48;++i) opening=gateGainStep(opening,1.0f,attack,release);
    for(int i=0;i<9600;++i) closing=gateGainStep(closing,0.0f,attack,release);
    if(std::fabs(opening-(1.0f-std::exp(-1.0f)))>0.003f ||
       std::fabs(closing-std::exp(-1.0f))>0.003f) std::exit(1);
}

struct CompressorRms {
    double leftDbfs;
    double rightDbfs;
    float gainReductionDb;
};

CompressorRms measureCompressorRms(float leftAmplitude,float rightAmplitude,
                                   float thresholdDb,float ratio)
{
    StrattTrack plugin;
    plugin.set(kOutput,0.0f);
    plugin.set(kPreamp,0.0f);
    plugin.set(kGateThresh,-80.0f);
    plugin.set(kCompThresh,thresholdDb);
    plugin.set(kCompRatio,ratio);
    plugin.set(kCompAttack,0.1f);
    plugin.set(kCompRelease,100.0f);
    plugin.set(kCompMakeup,0.0f);
    plugin.set(kDrive,0.0f);
    plugin.set(kCircuitMix,0.0f);
    plugin.prepare(48000.0,128);

    constexpr int blockFrames=128;
    constexpr int totalFrames=48000;
    constexpr int measureStart=24000;
    constexpr double twoPi=6.28318530717958647692;
    float inL[blockFrames],inR[blockFrames],outL[blockFrames],outR[blockFrames];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    double phase=0.0,sumL=0.0,sumR=0.0;
    int measured=0;
    for(int offset=0;offset<totalFrames;offset+=blockFrames) {
        for(int i=0;i<blockFrames;++i) {
            const float sine=static_cast<float>(std::sin(phase));
            inL[i]=leftAmplitude*sine;
            inR[i]=rightAmplitude*sine;
            phase+=twoPi*997.0/48000.0;
            if(phase>=twoPi) phase-=twoPi;
        }
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=blockFrames; context.sampleRate=48000.0;
        plugin.process(context);
        for(int i=0;i<blockFrames;++i) {
            if(!std::isfinite(outL[i])||!std::isfinite(outR[i])) {
                std::fprintf(stderr,"compressor audio response became non-finite\n");
                std::exit(1);
            }
            if(offset+i>=measureStart) {
                sumL+=static_cast<double>(outL[i])*outL[i];
                sumR+=static_cast<double>(outR[i])*outR[i];
                ++measured;
            }
        }
    }
    // The host-facing meter is refreshed asynchronously at 30 Hz.
    std::this_thread::sleep_for(std::chrono::milliseconds(45));
    return {
        10.0*std::log10(sumL/static_cast<double>(measured)),
        10.0*std::log10(sumR/static_cast<double>(measured)),
        plugin.get(kCompGR)
    };
}

double expectedSoftKneeReductionDb(double amplitude,float thresholdDb,float ratio)
{
    const double threshold=std::pow(10.0,static_cast<double>(thresholdDb)/20.0);
    const double overDb=20.0*std::log10(static_cast<double>(amplitude)/threshold);
    const double slope=1.0-1.0/static_cast<double>(ratio);
    if(overDb>=3.0) return slope*overDb;
    if(overDb>-3.0) {
        const double kneePosition=overDb+3.0;
        return slope*kneePosition*kneePosition/12.0;
    }
    return 0.0;
}

void checkCompressorAudioAccuracy()
{
    const float threshold=-24.0f;
    const CompressorRms belowUnity=measureCompressorRms(0.0316228f,0.0316228f,threshold,1.0f);
    const CompressorRms belowCompressed=measureCompressorRms(0.0316228f,0.0316228f,threshold,4.0f);
    if(!nearDb(belowUnity.leftDbfs-belowCompressed.leftDbfs,0.0,0.12)) {
        std::fprintf(stderr,"compressor must remain transparent below the soft knee: %.3f dB\n",
                     belowUnity.leftDbfs-belowCompressed.leftDbfs);
        std::exit(1);
    }

    const float atThreshold=static_cast<float>(std::pow(10.0,static_cast<double>(threshold)/20.0));
    const CompressorRms kneeUnity=measureCompressorRms(atThreshold,atThreshold,threshold,1.0f);
    const CompressorRms kneeCompressed=measureCompressorRms(atThreshold,atThreshold,threshold,4.0f);
    const double kneeMeasured=kneeUnity.leftDbfs-kneeCompressed.leftDbfs;
    const double kneeExpected=expectedSoftKneeReductionDb(atThreshold,threshold,4.0f);
    if(!nearDb(kneeMeasured,kneeExpected,0.18)) {
        std::fprintf(stderr,"compressor soft-knee output mismatch: expected %.3f dB, got %.3f dB\n",
                     kneeExpected,kneeMeasured);
        std::exit(1);
    }

    const float aboveKnee=0.2f;
    const CompressorRms aboveUnity=measureCompressorRms(aboveKnee,aboveKnee,threshold,1.0f);
    const CompressorRms aboveCompressed=measureCompressorRms(aboveKnee,aboveKnee,threshold,4.0f);
    const double aboveMeasured=aboveUnity.leftDbfs-aboveCompressed.leftDbfs;
    const double aboveExpected=expectedSoftKneeReductionDb(aboveKnee,threshold,4.0f);
    // The raw test amplitude is upstream of the console/input gain stages,
    // so the ideal transfer prediction has a small signal-path tolerance.
    if(!nearDb(aboveMeasured,aboveExpected,0.40)) {
        std::fprintf(stderr,"compressor steady-state ratio mismatch: expected %.3f dB, got %.3f dB\n",
                     aboveExpected,aboveMeasured);
        std::exit(1);
    }
    if(!nearDb(aboveMeasured,aboveCompressed.gainReductionDb,0.12)) {
        std::fprintf(stderr,"Comp GR does not match the measured audio gain change: audio %.3f dB, meter %.3f dB\n",
                     aboveMeasured,aboveCompressed.gainReductionDb);
        std::exit(1);
    }

    const CompressorRms stereoUnity=measureCompressorRms(0.8f,0.1f,threshold,1.0f);
    const CompressorRms stereoCompressed=measureCompressorRms(0.8f,0.1f,threshold,4.0f);
    const double leftReduction=stereoUnity.leftDbfs-stereoCompressed.leftDbfs;
    const double rightReduction=stereoUnity.rightDbfs-stereoCompressed.rightDbfs;
    if(!nearDb(leftReduction,rightReduction,0.12)) {
        std::fprintf(stderr,"compressor stereo link mismatch: L %.3f dB, R %.3f dB\n",
                     leftReduction,rightReduction);
        std::exit(1);
    }
}

void checkToneReset()
{
    StrattTrack plugin;
    plugin.set(kToneWarmth, 100.0f);
    plugin.set(kToneClarity, 100.0f);
    plugin.set(kGateThresh, -80.0f);
    plugin.prepare(48000.0, 128);
    double phase = 0.0;
    render(plugin, 0.02f, 120, phase);
    plugin.reset();

    float inL[128]={}, inR[128]={}, outL[128]={}, outR[128]={};
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    double peak=0.0;
    for(int block=0;block<8;++block) {
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=128; context.sampleRate=48000.0;
        plugin.process(context);
        for(int i=0;i<128;++i) {
            peak=std::max(peak,static_cast<double>(std::max(std::fabs(outL[i]),std::fabs(outR[i]))));
        }
    }
    if(peak>1.0e-8) {
        std::fprintf(stderr,"reset leaked tone-filter state into silence: peak %.9g\n",peak);
        std::exit(1);
    }
}

void checkToneAutomation()
{
    StrattTrack plugin;
    plugin.set(kToneWarmth,0.0f);
    plugin.set(kToneClarity,0.0f);
    plugin.set(kGateThresh,-80.0f);
    plugin.prepare(48000.0,128);
    double phase=1.57079632679489661923;
    render(plugin,0.02f,75,phase,40.0);
    plugin.set(kToneWarmth,100.0f);

    float inL[128],inR[128],outL[128],outR[128];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    constexpr double twoPi=6.28318530717958647692;
    double previous=0.0;
    bool hasPrevious=false;
    double maxStep=0.0;
    for(int block=0;block<40;++block) {
        for(int i=0;i<128;++i) {
            const float sample=0.02f*static_cast<float>(std::sin(phase));
            inL[i]=inR[i]=sample;
            phase+=twoPi*40.0/48000.0;
            if(phase>=twoPi) phase-=twoPi;
        }
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=128; context.sampleRate=48000.0;
        plugin.process(context);
        for(int i=0;i<128;++i) {
            if(!std::isfinite(outL[i])||!std::isfinite(outR[i])) {
                std::fprintf(stderr,"non-finite output during Warmth automation\n");
                std::exit(1);
            }
            if(hasPrevious) maxStep=std::max(maxStep,std::fabs(static_cast<double>(outL[i])-previous));
            previous=outL[i];
            hasPrevious=true;
        }
    }
    // A hard coefficient jump at a waveform peak would be several times larger.
    // The 10 ms control glide should keep the transition free of an audible step.
    if(maxStep>0.0015) {
        std::fprintf(stderr,"Warmth automation produced a discontinuity: %.9g\n",maxStep);
        std::exit(1);
    }
}

void checkFullPathStress()
{
    const double rates[] = {8000.0,44100.0,48000.0,96000.0};
    const int blocks[] = {32,128,512};
    for(double sr:rates) for(int blockFrames:blocks) {
        StrattTrack plugin;
        plugin.set(kOutput,6.0f);
        plugin.set(kPreamp,6.0f);
        plugin.set(kPhaseL,1.0f);
        plugin.set(kGateThresh,-60.0f);
        plugin.set(kGateRange,60.0f);
        plugin.set(kGateAttack,0.1f);
        plugin.set(kGateRelease,80.0f);
        plugin.set(kCompThresh,-24.0f);
        plugin.set(kCompRatio,12.0f);
        plugin.set(kCompAttack,0.1f);
        plugin.set(kCompRelease,80.0f);
        plugin.set(kCompMakeup,6.0f);
        plugin.set(kDrive,100.0f);
        plugin.set(kCircuitMix,100.0f);
        plugin.set(kPtLowFreq,3.0f);
        plugin.set(kPtLowBoost,13.5f);
        plugin.set(kPtLowAtten,17.5f);
        plugin.set(kPtHighFreq,6.0f);
        plugin.set(kPtHighBoost,18.0f);
        plugin.set(kPtBandwidth,0.0f);
        plugin.set(kPtHighAttenFreq,2.0f);
        plugin.set(kPtHighAtten,16.0f);
        plugin.set(kConsoleFader,1.0f);
        plugin.set(kInvertLR,1.0f);
        plugin.set(kWidth,200.0f);
        plugin.set(kCorrelation,100.0f);
        plugin.set(kBassMono,400.0f);
        plugin.set(kCsHpEnable,1.0f);
        plugin.set(kCsHpFreq,80.0f);
        plugin.set(kCsHpOrder,5.0f);
        plugin.set(kCsLpEnable,1.0f);
        plugin.set(kCsLpFreq,18000.0f);
        plugin.set(kCsLpOrder,5.0f);
        plugin.set(kMonoCompatibility,1.0f);
        plugin.set(kMonoThreshold,40.0f);
        plugin.set(kToneWarmth,100.0f);
        plugin.set(kToneClarity,100.0f);
        plugin.set(kVelvetColor,100.0f);
        for(int band=0;band<16;++band)
            plugin.set(kGraphicEq01+band,(band&1)?-12.0f:12.0f);
        plugin.prepare(sr,blockFrames);

        float inL[512],inR[512],outL[512],outR[512];
        const float* inputs[2]={inL,inR};
        float* outputs[2]={outL,outR};
        const int totalFrames=static_cast<int>(sr*0.15);
        const double twoPi=6.28318530717958647692;
        double phaseL=0.0,phaseR=0.37;
        int blockIndex=0;
        for(int offset=0;offset<totalFrames;offset+=blockFrames,++blockIndex) {
            const int count=std::min(blockFrames,totalFrames-offset);
            if(blockIndex%12==0) {
                const bool alternate=((blockIndex/12)&1)!=0;
                plugin.set(kDrive,alternate?25.0f:100.0f);
                plugin.set(kCircuitMix,alternate?40.0f:100.0f);
                plugin.set(kWidth,alternate?50.0f:200.0f);
                plugin.set(kMonoCompatibility,alternate?0.0f:1.0f);
                plugin.set(kToneWarmth,alternate?0.0f:100.0f);
                plugin.set(kToneClarity,alternate?100.0f:0.0f);
                plugin.set(kVelvetColor,alternate?0.0f:100.0f);
                plugin.set(kCompThresh,alternate?-18.0f:-30.0f);
                plugin.set(kCompRatio,alternate?3.0f:18.0f);
                plugin.set(kCsHpFreq,alternate?30.0f:250.0f);
                plugin.set(kCsLpFreq,alternate?16000.0f:21000.0f);
                plugin.set(kGraphicEq01+(blockIndex/12)%16,alternate?0.0f:12.0f);
            }
            for(int i=0;i<count;++i) {
                const int frame=offset+i;
                inL[i]=0.22f*static_cast<float>(std::sin(phaseL))
                      +0.08f*static_cast<float>(std::sin(phaseL*0.137));
                inR[i]=0.19f*static_cast<float>(std::sin(phaseR))
                      +0.06f*static_cast<float>(std::sin(phaseR*0.173));
                phaseL+=twoPi*997.0/sr;
                phaseR+=twoPi*3211.0/sr;
                if(frame%8191==0) inL[i]=std::numeric_limits<float>::quiet_NaN();
                if(frame%8191==1) inR[i]=std::numeric_limits<float>::infinity();
            }
            mpc::ProcessContext context;
            context.inputs=inputs; context.outputs=outputs;
            context.numInputs=2; context.numOutputs=2;
            context.numFrames=count; context.sampleRate=sr;
            plugin.process(context);
            for(int i=0;i<count;++i) {
                if(!std::isfinite(outL[i])||!std::isfinite(outR[i])||
                   std::fabs(outL[i])>256.0f||std::fabs(outR[i])>256.0f) {
                    std::fprintf(stderr,"full-path stress produced invalid output at %.0f Hz block %d frame %d: %.9g / %.9g\\n",
                                 sr,blockFrames,i,outL[i],outR[i]);
                    std::exit(1);
                }
            }
        }
    }
}

void checkMonoCompatibilityFull()
{
    StrattTrack plugin;
    plugin.set(kOutput,0.0f);
    plugin.set(kPreamp,0.0f);
    plugin.set(kGateThresh,-80.0f);
    plugin.set(kCompThresh,0.0f);
    plugin.set(kDrive,0.0f);
    plugin.set(kCircuitMix,0.0f);
    plugin.set(kWidth,200.0f);
    plugin.set(kMonoCompatibility,2.0f);
    plugin.set(kOutPan,0.0f);
    plugin.prepare(48000.0,128);
    float inL[128],inR[128],outL[128],outR[128];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    double phaseL=0.0,phaseR=0.73;
    const double twoPi=6.28318530717958647692;
    double maxDifference=0.0;
    for(int block=0;block<600;++block) {
        for(int i=0;i<128;++i) {
            inL[i]=0.3f*static_cast<float>(std::sin(phaseL));
            inR[i]=0.2f*static_cast<float>(std::sin(phaseR));
            phaseL+=twoPi*440.0/48000.0;
            phaseR+=twoPi*731.0/48000.0;
        }
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=128; context.sampleRate=48000.0;
        plugin.process(context);
        // Allow the fixed 3 Hz post-valve DC blocker to flush its channel-local history before comparing dual-mono outputs.
        if(block>400) for(int i=0;i<128;++i) {
            if(!std::isfinite(outL[i])||!std::isfinite(outR[i])) {
                std::fprintf(stderr,"Mono Compatibility Full produced non-finite output\\n");
                std::exit(1);
            }
            maxDifference=std::max(maxDifference,std::fabs(static_cast<double>(outL[i])-outR[i]));
        }
    }
    if(maxDifference>1.0e-5) {
        std::fprintf(stderr,"Mono Compatibility Full failed dual-mono convergence: %.9g\\n",maxDifference);
        std::exit(1);
    }
}



double measureMakeupAutomationSample(int hostBlock)
{
    StrattTrack plugin;
    plugin.set(kGateThresh,-80.0f);
    plugin.set(kCompThresh,0.0f);
    plugin.set(kCompRatio,1.0f);
    plugin.set(kCompMakeup,0.0f);
    plugin.set(kDrive,0.0f);
    plugin.set(kCircuitMix,0.0f);
    plugin.prepare(48000.0,hostBlock);
    float inL[512],inR[512],outL[512],outR[512];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    const double twoPi=6.28318530717958647692;
    double phase=0.0;
    float probe=0.0f;
    bool found=false;
    auto processFrames=[&](int count,int absoluteOffset) {
        for(int i=0;i<count;++i) {
            inL[i]=inR[i]=0.02f*static_cast<float>(std::sin(phase));
            phase+=twoPi*997.0/48000.0;
            if(phase>=twoPi) phase-=twoPi;
        }
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=count; context.sampleRate=48000.0;
        plugin.process(context);
        // Capture the same source-time sample after the plugin's fixed
        // 62-sample Sampler Taste latency has elapsed.
        for(int i=0;i<count;++i) if(absoluteOffset+i==317) {
            probe=outL[i];
            found=true;
        }
    };
    for(int offset=0;offset<4800;) {
        const int count=std::min(hostBlock,4800-offset);
        processFrames(count,offset);
        offset+=count;
    }
    plugin.set(kCompMakeup,24.0f);
    const int total=std::max(512,hostBlock);
    for(int offset=0;offset<total;) {
        const int count=std::min(hostBlock,total-offset);
        processFrames(count,offset);
        offset+=count;
    }
    if(!found || !std::isfinite(probe)) {
        std::fprintf(stderr,"compressor makeup automation probe was not rendered\n");
        std::exit(1);
    }
    return probe;
}

void checkDynamicsAutomationBlockInvariant()
{
    const double small=measureMakeupAutomationSample(32);
    const double medium=measureMakeupAutomationSample(128);
    const double large=measureMakeupAutomationSample(512);
    const double smallBlockDeltaDb=20.0*std::log10(std::fabs(small/medium));
    if(std::fabs(smallBlockDeltaDb)>0.6 || std::fabs(large-medium)>1.0e-5) {
        std::fprintf(stderr,"64-frame compressor-makeup glide mismatch: 32 %.9g (%.3f dB), 128 %.9g, 512 %.9g\n",
                     small,smallBlockDeltaDb,medium,large);
        std::exit(1);
    }
}




void processFilterTransitionBlock(StrattTrack& plugin,double& phase,float* captured,double frequency=3000.0)
{
    float inL[64],inR[64],outL[64],outR[64];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    const double step=6.28318530717958647692*frequency/48000.0;
    for(int i=0;i<64;++i) {
        const float sample=0.5f*static_cast<float>(std::sin(phase));
        inL[i]=inR[i]=sample;
        phase+=step;
        if(phase>=6.28318530717958647692) phase-=6.28318530717958647692;
    }
    mpc::ProcessContext context;
    context.inputs=inputs; context.outputs=outputs;
    context.numInputs=2; context.numOutputs=2;
    context.numFrames=64; context.sampleRate=48000.0;
    plugin.process(context);
    for(int i=0;i<64;++i) captured[i]=outL[i];
}

void checkRapidCleansweepOrderAutomationFor(int enableParam,int frequencyParam,
                                              int orderParam,double testFrequency,
                                              const char* label)
{
    StrattTrack changing,reference;
    for(StrattTrack* plugin:{&changing,&reference}) {
        plugin->set(kGateThresh,-80.0f);
        plugin->set(kCompThresh,0.0f);
        plugin->set(kCompRatio,1.0f);
        plugin->set(kCompMakeup,0.0f);
        plugin->set(kDrive,0.0f);
        plugin->set(kCircuitMix,0.0f);
        plugin->set(enableParam,1.0f);
        plugin->set(frequencyParam,1000.0f);
        plugin->set(orderParam,0.0f);
        plugin->prepare(48000.0,64);
    }
    double changingPhase=0.0,referencePhase=0.0;
    float changingOut[64],referenceOut[64];
    auto processPair=[&](double frequency) {
        processFilterTransitionBlock(changing,changingPhase,changingOut,frequency);
        processFilterTransitionBlock(reference,referencePhase,referenceOut,frequency);
    };
    for(int i=0;i<75;++i) processPair(testFrequency);

    changing.set(orderParam,5.0f);
    reference.set(orderParam,5.0f);
    processPair(testFrequency);

    // Retarget during the active fade. The old/new pair must remain untouched.
    changing.set(orderParam,1.0f);
    processPair(testFrequency);
    double maximumDifference=0.0;
    for(int i=0;i<64;++i)
        maximumDifference=std::max(maximumDifference,
            std::fabs(static_cast<double>(changingOut[i])-referenceOut[i]));
    if(!std::isfinite(maximumDifference)||maximumDifference>1.0e-6) {
        std::fprintf(stderr,
            "rapid Cleansweep %s retarget interrupted an active crossfade: max reference delta %.8g\n",
            label,maximumDifference);
        std::exit(1);
    }

    // Replace the queued target again before the first fade settles. The latest
    // request (order 4) must be applied at the same transition boundary as a
    // reference instance that receives order 4 only after the original fade.
    changing.set(orderParam,4.0f);
    for(int i=0;i<68;++i) processPair(testFrequency);
    reference.set(orderParam,4.0f);
    processPair(testFrequency);

    maximumDifference=0.0;
    for(int i=0;i<64;++i)
        maximumDifference=std::max(maximumDifference,
            std::fabs(static_cast<double>(changingOut[i])-referenceOut[i]));
    if(!std::isfinite(maximumDifference)||maximumDifference>1.0e-6) {
        std::fprintf(stderr,
            "rapid Cleansweep %s latest-order queue mismatch: max reference delta %.8g\n",
            label,maximumDifference);
        std::exit(1);
    }
}

void checkRapidCleansweepOrderAutomation()
{
    checkRapidCleansweepOrderAutomationFor(kCsHpEnable,kCsHpFreq,kCsHpOrder,3000.0,"HP");
    checkRapidCleansweepOrderAutomationFor(kCsLpEnable,kCsLpFreq,kCsLpOrder,300.0,"LP");
}

struct StereoMetrics { double leftRms=0.0, rightRms=0.0, differenceRms=0.0; };

StereoMetrics measureStereoScenario(float width,float correlation,float bassMono,
                                    int monoMode,double frequency,double rightPolarity,
                                    float panLeft=-100.0f,int frames=24000)
{
    StrattTrack plugin;
    plugin.set(kGateThresh,-80.0f);
    plugin.set(kCompThresh,0.0f);
    plugin.set(kDrive,0.0f);
    plugin.set(kCircuitMix,0.0f);
    plugin.set(kWidth,width);
    plugin.set(kCorrelation,correlation);
    plugin.set(kBassMono,bassMono);
    plugin.set(kMonoCompatibility,static_cast<float>(monoMode));
    plugin.set(kPanL,panLeft);
    plugin.set(kPanR,100.0f);
    plugin.prepare(48000.0,128);
    float inL[128],inR[128],outL[128],outR[128];
    const float* inputs[2]={inL,inR};
    float* outputs[2]={outL,outR};
    const double twoPi=6.28318530717958647692;
    double phase=0.0,left=0.0,right=0.0,difference=0.0;
    int measured=0;
    for(int offset=0;offset<frames;offset+=128) {
        const int count=std::min(128,frames-offset);
        for(int i=0;i<count;++i) {
            const float sample=0.005f*static_cast<float>(std::sin(phase));
            inL[i]=sample;
            inR[i]=static_cast<float>(rightPolarity)*sample;
            phase+=twoPi*frequency/48000.0;
            if(phase>=twoPi) phase-=twoPi;
        }
        mpc::ProcessContext context;
        context.inputs=inputs; context.outputs=outputs;
        context.numInputs=2; context.numOutputs=2;
        context.numFrames=count; context.sampleRate=48000.0;
        plugin.process(context);
        if(offset>=frames/2) for(int i=0;i<count;++i) {
            if(!std::isfinite(outL[i])||!std::isfinite(outR[i])) {
                std::fprintf(stderr,"stereo-control scenario produced non-finite output\\n");
                std::exit(1);
            }
            left+=static_cast<double>(outL[i])*outL[i];
            right+=static_cast<double>(outR[i])*outR[i];
            const double delta=static_cast<double>(outL[i])-outR[i];
            difference+=delta*delta;
            ++measured;
        }
    }
    const double scale=1.0/static_cast<double>(measured);
    StereoMetrics result;
    result.leftRms=std::sqrt(left*scale);
    result.rightRms=std::sqrt(right*scale);
    result.differenceRms=std::sqrt(difference*scale);
    return result;
}

void checkStereoControlIntegration()
{
    // Use correlated but level-asymmetric channels: this provides real Side
    // energy while leaving positive covariance, so Width expansion remains allowed.
    const StereoMetrics mono=measureStereoScenario(0.0f,0.0f,20.0f,0,997.0, 0.5);
    const StereoMetrics normal=measureStereoScenario(100.0f,0.0f,20.0f,0,997.0, 0.5);
    const StereoMetrics wide=measureStereoScenario(200.0f,0.0f,20.0f,0,997.0, 0.5);
    if(mono.differenceRms>1.0e-7 || !(normal.differenceRms>1.0e-4) ||
       std::fabs(wide.differenceRms/normal.differenceRms-2.0)>0.06) {
        std::fprintf(stderr,"Width integration mismatch: mono %.8g normal %.8g wide %.8g\\n",
                     mono.differenceRms,normal.differenceRms,wide.differenceRms);
        std::exit(1);
    }

    const StereoMetrics correlation=measureStereoScenario(100.0f,100.0f,20.0f,0,997.0,-1.0);
    const StereoMetrics autoMono=measureStereoScenario(100.0f,0.0f,20.0f,1,997.0,-1.0);
    const StereoMetrics off=measureStereoScenario(100.0f,0.0f,20.0f,0,997.0,-1.0);
    if(correlation.differenceRms>1.0e-6 || autoMono.differenceRms>1.0e-6 ||
       !(off.differenceRms>1.0e-4)) {
        std::fprintf(stderr,"Correlation/Mono Compatibility integration mismatch: corr %.8g auto %.8g off %.8g\\n",
                     correlation.differenceRms,autoMono.differenceRms,off.differenceRms);
        std::exit(1);
    }

    const StereoMetrics bassLow=measureStereoScenario(100.0f,0.0f,400.0f,0,40.0,-1.0);
    const StereoMetrics bassHigh=measureStereoScenario(100.0f,0.0f,400.0f,0,1000.0,-1.0);
    if(!(bassHigh.differenceRms>1.0e-4) ||
       !(bassLow.differenceRms < bassHigh.differenceRms*0.15)) {
        std::fprintf(stderr,"Bass Mono integration mismatch: 40 Hz %.8g, 1 kHz %.8g\\n",
                     bassLow.differenceRms,bassHigh.differenceRms);
        std::exit(1);
    }

    const StereoMetrics hardLeft=measureStereoScenario(100.0f,0.0f,20.0f,0,997.0,0.0,-100.0f);
    const StereoMetrics hardRight=measureStereoScenario(100.0f,0.0f,20.0f,0,997.0f,0.0,100.0f);
    if(!(hardLeft.leftRms>1.0e-4) || hardLeft.rightRms>0.02*hardLeft.leftRms ||
       hardRight.leftRms>0.02*hardRight.rightRms || !(hardRight.rightRms>1.0e-4)) {
        std::fprintf(stderr,"Input pan integration mismatch: L %.8g/%.8g R %.8g/%.8g\\n",
                     hardLeft.leftRms,hardLeft.rightRms,hardRight.leftRms,hardRight.rightRms);
        std::exit(1);
    }
}

}

int main()
{
    checkCompressorAudioAccuracy();
    // RBJ Pultec/shelf designs must retain stable, accurate responses at the
    // supported sample-rate boundaries, including controls close to Nyquist.
    for(double sr : {8000.0,44100.0,48000.0,96000.0,192000.0,384000.0}) {
        const float sampleRate=static_cast<float>(sr);
        const float edge=0.45f*sampleRate;
        Biquad lowShelf,highShelf,resonant;
        lowShelf.shelf(sampleRate,edge,6.0f,false);
        highShelf.shelf(sampleRate,edge,-6.0f,true);
        resonant.resonantBoost(sampleRate,edge,1.6f,18.0f);
        const Biquad* filters[]={&lowShelf,&highShelf,&resonant};
        for(const Biquad* filter:filters) {
            if(!std::isfinite(filter->b0)||!std::isfinite(filter->b1)||
               !std::isfinite(filter->b2)||!std::isfinite(filter->a1)||
               !std::isfinite(filter->a2)||!(std::fabs(filter->a2)<1.0f)||
               !(1.0f+filter->a1+filter->a2>1.0e-7f)||
               !(1.0f-filter->a1+filter->a2>1.0e-7f)) {
                std::fprintf(stderr,"unstable RBJ coefficient design at %.0f Hz\n",sr);
                return 1;
            }
        }
        if(!nearDb(responseDb(lowShelf,sr,0.0),6.0,0.015)||
           !nearDb(responseDb(highShelf,sr,sr*0.5),-6.0,0.015)||
           !nearDb(responseDb(resonant,sr,edge),18.0,0.02)) {
            std::fprintf(stderr,"RBJ response precision mismatch at %.0f Hz\n",sr);
            return 1;
        }
    }

    // Independent RBJ coefficient-response checks.
    Biquad warmLow, warmHigh, clarityLow, clarityPresence, neutral;
    warmLow.shelf(48000.0f,180.0f,1.5f,false);
    warmHigh.shelf(48000.0f,10000.0f,-1.25f,true);
    clarityLow.bell(48000.0f,280.0f,0.75f,-1.5f);
    clarityPresence.bell(48000.0f,3200.0f,0.80f,1.75f);
    neutral.shelf(48000.0f,180.0f,0.0f,false);
    if (!nearDb(responseDb(warmLow,48000.0,0.0),1.5) ||
        !nearDb(responseDb(warmHigh,48000.0,24000.0),-1.25) ||
        !nearDb(responseDb(clarityLow,48000.0,280.0),-1.5) ||
        !nearDb(responseDb(clarityPresence,48000.0,3200.0),1.75) ||
        !nearDb(responseDb(neutral,48000.0,0.0),0.0)) {
        std::fprintf(stderr, "Warmth/Clarity RBJ response does not match its specified contour\n");
        return 1;
    }

    // Verify that zero-gain RBJ sections are an identity transfer, not merely
    // "close enough" in the design equations.
    Biquad zeroGain[4];
    zeroGain[0].shelf(48000.0f,180.0f,0.0f,false);
    zeroGain[1].shelf(48000.0f,10000.0f,0.0f,true);
    zeroGain[2].bell(48000.0f,280.0f,0.75f,0.0f);
    zeroGain[3].bell(48000.0f,3200.0f,0.80f,0.0f);
    for(const Biquad& filter:zeroGain) {
        // RBJ's zero-gain form may retain identical pole/zero coefficients;
        // test transfer-function identity rather than requiring canonical taps.
        if(std::fabs(filter.b0-1.0f)>1.0e-6f ||
           std::fabs(filter.b1-filter.a1)>1.0e-6f ||
           std::fabs(filter.b2-filter.a2)>1.0e-6f) {
            std::fprintf(stderr,"zero-gain tone filter numerator/denominator do not cancel\n");
            return 1;
        }
        for(double frequency : {20.0,100.0,1000.0,10000.0,20000.0}) {
            if(!nearDb(responseDb(filter,48000.0,frequency),0.0,1.0e-5)) {
                std::fprintf(stderr,"zero-gain tone filter is not unity at %.0f Hz\n",frequency);
                return 1;
            }
        }
    }

    // Exercise the real plugin process() output, not just standalone filters.
    // The measured delta must agree with the independently evaluated RBJ curve.
    for(const auto& rateAndBlock : {std::pair<double,int>{44100.0,32},
                                    std::pair<double,int>{48000.0,128},
                                    std::pair<double,int>{96000.0,512}}) {
        const double sr=rateAndBlock.first;
        const int block=rateAndBlock.second;
        Biquad wl,wh,cl,cp;
        wl.shelf(static_cast<float>(sr),180.0f,1.5f,false);
        wh.shelf(static_cast<float>(sr),10000.0f,-1.25f,true);
        cl.bell(static_cast<float>(sr),280.0f,0.75f,-1.5f);
        cp.bell(static_cast<float>(sr),3200.0f,0.80f,1.75f);
        checkToneResponse("Warmth low shelf",sr,40.0,100.0f,0.0f,responseDb(wl,sr,40.0),block);
        checkToneResponse("Warmth high shelf",sr,18000.0,100.0f,0.0f,responseDb(wh,sr,18000.0),block);
        checkToneResponse("Clarity low-mid cut",sr,280.0,0.0f,100.0f,responseDb(cl,sr,280.0),block);
        checkToneResponse("Clarity presence",sr,3200.0,0.0f,100.0f,responseDb(cp,sr,3200.0),block);
        checkToneResponse("Combined tone at 280 Hz",sr,280.0,100.0f,100.0f,
            responseDb(wl,sr,280.0)+responseDb(wh,sr,280.0)+responseDb(cl,sr,280.0)+responseDb(cp,sr,280.0),block);
        checkToneResponse("Combined tone at 3.2 kHz",sr,3200.0,100.0f,100.0f,
            responseDb(wl,sr,3200.0)+responseDb(wh,sr,3200.0)+responseDb(cl,sr,3200.0)+responseDb(cp,sr,3200.0),block);
    }
    // At 8 kHz, the 5/8/12.5/20 kHz EQ bands must bypass rather than stack at 3.6 kHz.
    for(int band=12;band<16;++band)
        checkToneResponse("unavailable upper graphic band bypass",8000.0,3000.0,0.0f,0.0f,0.0,128,band,12.0f);

    checkDynamicsTransferQuality();
    checkToneReset();
    checkToneAutomation();
    checkFullPathStress();
    checkMonoCompatibilityFull();
    checkStereoControlIntegration();
    checkDynamicsAutomationBlockInvariant();
    checkRapidCleansweepOrderAutomation();

    StrattTrack plugin;
    AEffect fakeEffect{};
    testMainThread=std::this_thread::get_id();
    hostNotifications.store(0,std::memory_order_relaxed);
    hostCallbackOnAudioThread.store(false,std::memory_order_relaxed);
    plugin.effect_=&fakeEffect;
    plugin.host_=&telemetryHostCallback;
    plugin.prepare(48000.0, kFrames);
    const mpc::Param& compGrParam=plugin.param(kCompGR);
    if (plugin.numParams() != 75 || compGrParam.automatable || !compGrParam.transient || compGrParam.max != 132.0f) {
        std::fprintf(stderr, "Comp GR telemetry contract: params=%d index=%d automatable=%d transient=%d\n", plugin.numParams(), kCompGR, compGrParam.automatable?1:0, compGrParam.transient?1:0);
        return 1;
    }
    if (plugin.get(kToneWarmth) != 0.0f || plugin.get(kToneClarity) != 0.0f) {
        std::fprintf(stderr, "Warmth and Clarity must default to neutral\n");
        return 1;
    }
    if (std::fabs(plugin.get(kCompGR)) > 1.0e-6f) {
        std::fprintf(stderr, "Comp GR must reset to 0 dB\n");
        return 1;
    }
    plugin.set(kCompThresh, -24.0f);
    plugin.set(kCompRatio, 4.0f);
    plugin.set(kCompAttack, 0.1f);
    plugin.set(kCompRelease, 100.0f);
    plugin.set(kGateThresh, -80.0f);
    plugin.set(kPreamp, 0.0f);
    double phase = 0.0;
    render(plugin, 0.01f, 100, phase);
    if (!waitForTelemetry(plugin,0.1f,0.0f) || !waitForHostNotifications(1)) {
        std::fprintf(stderr, "idle Comp GR telemetry was not published to the host\n");
        return 1;
    }
    if (plugin.get(kCompGR) > 0.1f) {
        std::fprintf(stderr, "below-threshold signal must show no compressor gain reduction: %.3f dB\n", plugin.get(kCompGR));
        return 1;
    }
    const int notificationsBeforeCompression=hostNotifications.load(std::memory_order_relaxed);
    render(plugin, 0.8f, 400, phase);
    if (!waitForTelemetry(plugin,60.0f,2.0f) ||
        hostNotifications.load(std::memory_order_relaxed)<=notificationsBeforeCompression) {
        std::fprintf(stderr, "compressor gain reduction was not published to the host\n");
        return 1;
    }
    const float compressed = plugin.get(kCompGR);
    if (!std::isfinite(compressed) || compressed < 2.0f || compressed > 60.0f) {
        std::fprintf(stderr, "loud signal must show bounded positive gain reduction: %.3f dB\n", compressed);
        return 1;
    }
    const std::string display = plugin.displayText(kCompGR);
    if (display.find("dB") == std::string::npos) {
        std::fprintf(stderr, "Comp GR display must include dB units: %s\n", display.c_str());
        return 1;
    }

    // Exercise the upper meter range with real post-EQ programme level. The
    // old 60 dB clamp concealed valid reductions above the former readout limit.
    plugin.set(kCompThresh,-40.0f);
    plugin.set(kCompRatio,20.0f);
    plugin.set(kPreamp,18.0f);
    plugin.set(kGraphicEq01+5,12.0f);
    plugin.set(kGraphicEq01+6,12.0f);
    plugin.set(kGraphicEq01+7,12.0f);
    render(plugin,0.8f,400,phase);
    if(!waitForTelemetry(plugin,132.0f,60.1f)) {
        std::fprintf(stderr,"Comp GR telemetry clipped at the old 60 dB ceiling: %.3f dB\n",plugin.get(kCompGR));
        return 1;
    }
    const std::string highDisplay=plugin.displayText(kCompGR);
    if(highDisplay.find("dB")==std::string::npos) {
        std::fprintf(stderr,"high Comp GR readout lost its dB unit: %s\n",highDisplay.c_str());
        return 1;
    }

    render(plugin, 0.0f, 500, phase);
    if (!waitForTelemetry(plugin,0.2f,0.0f)) {
        std::fprintf(stderr, "compressor release telemetry did not return to zero\n");
        return 1;
    }
    if (plugin.get(kCompGR) > 0.2f) {
        std::fprintf(stderr, "compressor release must return Comp GR near 0 dB: %.3f dB\n", plugin.get(kCompGR));
        return 1;
    }
    plugin.reset();
    if (!waitForTelemetry(plugin,1.0e-6f,0.0f)) {
        std::fprintf(stderr, "Comp GR reset was not published\n");
        return 1;
    }
    if (hostCallbackOnAudioThread.load(std::memory_order_relaxed)) {
        std::fprintf(stderr, "host automation callback ran on the audio/test thread\n");
        return 1;
    }
    if (std::fabs(plugin.get(kCompGR)) > 1.0e-6f) {
        std::fprintf(stderr, "Comp GR reset must clear telemetry\n");
        return 1;
    }
    std::puts("StrattTrack live telemetry and full-path Warmth/Clarity/Velvet audio regressions OK");
    return 0;
}
