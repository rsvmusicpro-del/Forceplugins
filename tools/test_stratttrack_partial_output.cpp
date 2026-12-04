// SPDX-License-Identifier: MIT
// Regression: a missing left output buffer must not suppress a valid right channel.
#include "../plugins/StrattTrack/src/StrattTrack.cpp"

#include <cmath>
#include <cstdio>

int main()
{
    StrattTrack plugin;
    plugin.prepare(44100.0, 128);

    constexpr int frames = 512;
    float inputLeft[frames];
    float inputRight[frames];
    float outputRight[frames];
    for (int i = 0; i < frames; ++i) {
        const float sample = 0.2f * std::sin(
            2.0f * 3.14159265358979323846f * 440.0f *
            static_cast<float>(i) / 44100.0f);
        inputLeft[i] = sample;
        inputRight[i] = sample;
        outputRight[i] = 123.0f;
    }

    const float* inputs[2] = {inputLeft, inputRight};
    float* outputs[2] = {nullptr, outputRight};
    mpc::ProcessContext context;
    context.inputs = inputs;
    context.outputs = outputs;
    context.numInputs = 2;
    context.numOutputs = 2;
    context.numFrames = frames;
    context.sampleRate = 44100.0;

    plugin.process(context);

    bool changed = false;
    for (int i = 0; i < frames; ++i) {
        if (!std::isfinite(outputRight[i])) {
            std::fprintf(stderr, "non-finite right output at frame %d\n", i);
            return 1;
        }
        if (outputRight[i] != 123.0f) changed = true;
    }
    if (!changed) {
        std::fprintf(stderr, "valid right output was not processed when left buffer was null\n");
        return 1;
    }

    // A mono output still needs its sole destination; the callback must fail closed.
    float* monoOutputs[1] = {nullptr};
    context.outputs = monoOutputs;
    context.numOutputs = 1;
    plugin.process(context);

    std::puts("StrattTrack partial stereo output regression: PASS");
    return 0;
}
