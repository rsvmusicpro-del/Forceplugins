// SPDX-License-Identifier: MIT
// Regression: each valid stereo destination is processed independently when
// the opposite output buffer is absent. A null mono destination must fail closed.
#include "../plugins/StrattTrack/src/StrattTrack.cpp"

#include <cmath>
#include <cstdio>
#include <limits>

namespace {
constexpr int kFrames = 512;
constexpr float kSentinel = 123.0f;

void makeInput(float* left, float* right)
{
    for (int i = 0; i < kFrames; ++i) {
        const float sample = 0.2f * std::sin(
            2.0f * 3.14159265358979323846f * 440.0f *
            static_cast<float>(i) / 44100.0f);
        left[i] = sample;
        right[i] = sample;
    }
}

bool changedAndFinite(const float* samples, const char* channel)
{
    bool changed = false;
    for (int i = 0; i < kFrames; ++i) {
        if (!std::isfinite(samples[i])) {
            std::fprintf(stderr, "non-finite %s output at frame %d\n", channel, i);
            return false;
        }
        changed = changed || samples[i] != kSentinel;
    }
    if (!changed) {
        std::fprintf(stderr, "valid %s output was not processed\n", channel);
        return false;
    }
    return true;
}
} // namespace

int main()
{
    // Control smoothers must not retain subnormal tails after automation settles.
    Smooth tinySmoother;
    tinySmoother.snap(1.0e-31f);
    if(tinySmoother.next(0.0f,0.5f)!=0.0f) return 3;

    Channel driveState;
    driveState.drivePathActive=true;
    driveState.driveMidActive=true;
    driveState.reset();
    if(driveState.drivePathActive || driveState.driveMidActive) return 4;

    StrattTrack metadata;
    if (metadata.info().latencySamples != 62) {
        std::fprintf(stderr, "StrattTrack must advertise its fixed 62-sample DSP latency\n");
        return 2;
    }
    float inputLeft[kFrames], inputRight[kFrames];
    float outputLeft[kFrames], outputRight[kFrames];
    makeInput(inputLeft, inputRight);
    const float* inputs[2] = {inputLeft, inputRight};

    // Missing left output must not suppress a valid right output.
    {
        StrattTrack plugin;
        plugin.prepare(44100.0, 128);
        for (int i = 0; i < kFrames; ++i) outputRight[i] = kSentinel;
        float* outputs[2] = {nullptr, outputRight};
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = outputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = kFrames;
        context.sampleRate = 44100.0;
        plugin.process(context);
        if (!changedAndFinite(outputRight, "right")) return 1;
    }

    // The symmetric case protects hosts with a missing right destination.
    {
        StrattTrack plugin;
        plugin.prepare(44100.0, 128);
        for (int i = 0; i < kFrames; ++i) outputLeft[i] = kSentinel;
        float* outputs[2] = {outputLeft, nullptr};
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = outputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = kFrames;
        context.sampleRate = 44100.0;
        plugin.process(context);
        if (!changedAndFinite(outputLeft, "left")) return 1;
    }

    // A mono host with a null sole destination must fail closed without a crash.
    {
        StrattTrack plugin;
        plugin.prepare(44100.0, 128);
        float* monoOutputs[1] = {nullptr};
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = monoOutputs;
        context.numInputs = 2;
        context.numOutputs = 1;
        context.numFrames = kFrames;
        context.sampleRate = 44100.0;
        plugin.process(context);
    }

    // Corrupt samples must be contained at the input boundary and must not
    // poison recursive DSP state or prevent subsequent valid audio from passing.
    {
        StrattTrack plugin;
        plugin.prepare(44100.0, 128);
        makeInput(inputLeft, inputRight);
        inputLeft[127] = std::numeric_limits<float>::quiet_NaN();
        inputRight[128] = std::numeric_limits<float>::infinity();
        inputLeft[129] = -std::numeric_limits<float>::infinity();
        for (int i = 0; i < kFrames; ++i) {
            outputLeft[i] = kSentinel;
            outputRight[i] = kSentinel;
        }
        float* outputs[2] = {outputLeft, outputRight};
        mpc::ProcessContext context;
        context.inputs = inputs;
        context.outputs = outputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = kFrames;
        context.sampleRate = 44100.0;
        plugin.process(context);
        if (!changedAndFinite(outputLeft, "left after corrupt input")) return 1;
        if (!changedAndFinite(outputRight, "right after corrupt input")) return 1;
        if (std::fabs(outputLeft[kFrames - 1]) < 1.0e-5f ||
            std::fabs(outputRight[kFrames - 1]) < 1.0e-5f) {
            std::fprintf(stderr, "valid audio did not recover after NaN/Inf input\n");
            return 1;
        }
    }

    // Drive reactivation after a long dry interval must match a fresh dry-path
    // reference. This exercises the active -> bypass -> active state lifecycle.
    {
        StrattTrack transitioned,reference;
        transitioned.set(17,75.0f);
        transitioned.set(18,100.0f);
        transitioned.set(61,3.0f); // Mid OD exercises the optional mid-band filters.
        reference.set(17,0.0f);
        reference.set(18,100.0f);
        reference.set(61,3.0f);
        transitioned.prepare(44100.0, kFrames);
        reference.prepare(44100.0, kFrames);
        float transitionedL[kFrames],transitionedR[kFrames];
        float referenceL[kFrames],referenceR[kFrames];
        auto processBlock=[&](StrattTrack& plugin,float* outL,float* outR) {
            const float* in[2]={inputLeft,inputRight};
            float* out[2]={outL,outR};
            mpc::ProcessContext context;
            context.inputs=in; context.outputs=out;
            context.numInputs=2; context.numOutputs=2;
            context.numFrames=kFrames; context.sampleRate=44100.0;
            plugin.process(context);
        };
        for(int block=0;block<12;++block) {
            for(int i=0;i<kFrames;++i) {
                const int n=block*kFrames+i;
                const float sample=0.15f*std::sin(2.0f*3.14159265358979323846f*330.0f*n/44100.0f);
                inputLeft[i]=sample; inputRight[i]=sample*0.8f;
            }
            processBlock(transitioned,transitionedL,transitionedR);
            processBlock(reference,referenceL,referenceR);
        }
        transitioned.set(17,0.0f);
        // Three seconds of silence lets downstream nonlinear memories settle,
        // while the Drive circuit and its mid filters cross into bypass.
        for(int block=0;block<259;++block) {
            for(int i=0;i<kFrames;++i) inputLeft[i]=inputRight[i]=0.0f;
            processBlock(transitioned,transitionedL,transitionedR);
            processBlock(reference,referenceL,referenceR);
        }
        transitioned.set(17,75.0f);
        reference.set(17,75.0f);
        for(int i=0;i<kFrames;++i) {
            const float sample=0.15f*std::sin(2.0f*3.14159265358979323846f*330.0f*i/44100.0f);
            inputLeft[i]=sample; inputRight[i]=sample*0.8f;
        }
        processBlock(transitioned,transitionedL,transitionedR);
        processBlock(reference,referenceL,referenceR);
        for(int i=0;i<kFrames;++i) {
            if(std::fabs(transitionedL[i]-referenceL[i])>1.0e-5f ||
               std::fabs(transitionedR[i]-referenceR[i])>1.0e-5f) {
                std::fprintf(stderr,"Drive reactivation retained stale state at frame %d\n",i);
                return 5;
            }
        }
    }

    std::puts("StrattTrack partial stereo output regressions: PASS");
    return 0;
}
