// Runtime integration regression for StrattTrack gate timing.
// SPDX-License-Identifier: MIT
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
constexpr int kBlock = 128;
constexpr double kSampleRate = 48000.0;
constexpr double kTwoPi = 6.28318530717958647692;

struct RmsPair { double reference = 0.0; double gated = 0.0; };

RmsPair renderSegment(StrattTrack& reference, StrattTrack& gated,
                      int frames, float amplitude, double& phase,
                      int measureStart = 0, int measureEnd = 0)
{
    float inL[kBlock], inR[kBlock], refL[kBlock], refR[kBlock];
    float gateL[kBlock], gateR[kBlock];
    const float* inputs[2] = {inL, inR};
    float* referenceOutputs[2] = {refL, refR};
    float* gatedOutputs[2] = {gateL, gateR};
    double referenceEnergy = 0.0, gatedEnergy = 0.0;
    int measured = 0;

    for (int offset = 0; offset < frames; offset += kBlock) {
        const int count = std::min(kBlock, frames - offset);
        for (int i = 0; i < count; ++i) {
            const float sample = amplitude * static_cast<float>(std::sin(phase));
            inL[i] = inR[i] = sample;
            phase += kTwoPi * 997.0 / kSampleRate;
            if (phase >= kTwoPi) phase -= kTwoPi;
        }

        mpc::ProcessContext context;
        context.inputs = inputs;
        context.numInputs = 2;
        context.numOutputs = 2;
        context.numFrames = count;
        context.sampleRate = kSampleRate;

        context.outputs = referenceOutputs;
        reference.process(context);
        context.outputs = gatedOutputs;
        gated.process(context);

        for (int i = 0; i < count; ++i) {
            if (!std::isfinite(refL[i]) || !std::isfinite(gateL[i]) ||
                !std::isfinite(refR[i]) || !std::isfinite(gateR[i])) {
                std::fprintf(stderr, "gate runtime regression produced non-finite audio\n");
                std::exit(1);
            }
            const int frame = offset + i;
            if (frame >= measureStart && frame < measureEnd) {
                referenceEnergy += static_cast<double>(refL[i]) * refL[i];
                gatedEnergy += static_cast<double>(gateL[i]) * gateL[i];
                ++measured;
            }
        }
    }

    if (measureEnd > measureStart && (measured == 0 || !(referenceEnergy > 1.0e-20))) {
        std::fprintf(stderr, "gate runtime regression measurement window is empty\n");
        std::exit(1);
    }
    RmsPair result;
    if (measureEnd <= measureStart) return result;
    result.reference = std::sqrt(referenceEnergy / measured);
    result.gated = std::sqrt(gatedEnergy / measured);
    return result;
}

double gainRatio(const RmsPair& pair)
{
    return pair.gated / pair.reference;
}

void configure(StrattTrack& plugin, bool gateEnabled)
{
    plugin.set(kOutput, 0.0f);
    plugin.set(kPreamp, 0.0f);
    plugin.set(kGateThresh, gateEnabled ? -30.0f : -80.0f);
    plugin.set(kGateRange, 60.0f);
    plugin.set(kGateAttack, 10.0f);
    plugin.set(kGateRelease, 200.0f);
    plugin.set(kGateHold, 40.0f);
    plugin.set(kCompMix, 100.0f);
    plugin.set(kCompThresh, 0.0f);
    plugin.set(kCompRatio, 1.0f);
    plugin.set(kCompMakeup, 0.0f);
    plugin.set(kDrive, 0.0f);
    plugin.set(kCircuitMix, 0.0f);
    plugin.prepare(kSampleRate, kBlock);
}

void checkGateAttackAndRelease()
{
    StrattTrack reference, gated;
    configure(reference, false);
    configure(gated, true);
    double phase = 0.0;

    // Keep the signal below threshold long enough for the gate to reach its floor.
    renderSegment(reference, gated, 57600, 0.005f, phase);

    // Opening should follow the requested 10 ms Attack, not a fixed 2 ms slew.
    const RmsPair attack = renderSegment(reference, gated, 3840, 0.20f, phase, 480, 720);
    const double attackGain = gainRatio(attack);
    if (!std::isfinite(attackGain) || attackGain < 0.48 || attackGain > 0.88) {
        std::fprintf(stderr, "10 ms gate attack timing mismatch: measured gain %.4f\n", attackGain);
        std::exit(1);
    }

    // After the detector's fast 10 ms release and 3 dB hysteresis, the audible
    // envelope must take the configured 200 ms to close.
    const RmsPair release = renderSegment(reference, gated, 12000, 0.005f, phase, 10560, 11520);
    const double releaseGain = gainRatio(release);
    if (!std::isfinite(releaseGain) || releaseGain < 0.22 || releaseGain > 0.58) {
        std::fprintf(stderr, "200 ms gate release timing mismatch: measured gain %.4f\n", releaseGain);
        std::exit(1);
    }

    if (releaseGain >= attackGain) {
        std::fprintf(stderr, "gate release did not close below the measured opening envelope\n");
        std::exit(1);
    }
}

void checkGateHold()
{
    StrattTrack reference, gated;
    configure(reference, false);
    configure(gated, true);
    gated.set(kGateHold, 80.0f);
    gated.reset();
    double phase = 0.0;
    renderSegment(reference, gated, 48000, 0.20f, phase);
    const RmsPair held = renderSegment(reference, gated, 4800, 0.005f, phase, 1680, 2640);
    const double heldGain = gainRatio(held);
    if (!std::isfinite(heldGain) || heldGain < 0.90) {
        std::fprintf(stderr, "80 ms gate hold released too early: gain %.4f\n", heldGain);
        std::exit(1);
    }
    const RmsPair closed = renderSegment(reference, gated, 9600, 0.005f, phase, 7200, 8400);
    const double closedGain = gainRatio(closed);
    if (!std::isfinite(closedGain) || closedGain > 0.80) {
        std::fprintf(stderr, "gate did not begin closing after hold: gain %.4f\\n", closedGain);
        std::exit(1);
    }
}

void configureParallel(StrattTrack& plugin, float mix)
{
    configure(plugin, false);
    plugin.set(kGateHold, 0.0f);
    plugin.set(kCompThresh, -20.0f);
    plugin.set(kCompRatio, 10.0f);
    plugin.set(kCompAttack, 1.0f);
    plugin.set(kCompRelease, 100.0f);
    plugin.set(kCompMix, mix);
    plugin.reset();
}


void configureParallelReference(StrattTrack& plugin)
{
    configure(plugin, false);
    plugin.set(kGateHold, 0.0f);
    plugin.set(kCompThresh, -20.0f);
    plugin.set(kCompRatio, 1.0f);
    plugin.set(kCompAttack, 1.0f);
    plugin.set(kCompRelease, 100.0f);
    plugin.set(kCompMix, 0.0f);
    plugin.reset();
}

void checkParallelCompression()
{
    StrattTrack dryReference, halfReference, wetReference, dry, half, wet;
    configureParallelReference(dryReference);
    configureParallelReference(halfReference);
    configureParallelReference(wetReference);
    configureParallel(dry, 0.0f);
    configureParallel(half, 50.0f);
    configureParallel(wet, 100.0f);
    double phaseDry = 0.0, phaseHalf = 0.0, phaseWet = 0.0;
    const RmsPair dryLevel = renderSegment(dryReference, dry, 48000, 0.50f, phaseDry, 24000, 48000);
    const RmsPair halfLevel = renderSegment(halfReference, half, 48000, 0.50f, phaseHalf, 24000, 48000);
    const RmsPair wetLevel = renderSegment(wetReference, wet, 48000, 0.50f, phaseWet, 24000, 48000);
    const double dryRms = dryLevel.gated;
    const double halfRms = halfLevel.gated;
    const double wetRms = wetLevel.gated;
    if (!(wetRms < dryRms * 0.60 && halfRms < dryRms * 0.90 &&
          halfRms > wetRms * 1.10 && std::isfinite(halfRms))) {
        std::fprintf(stderr, "parallel compressor blend mismatch: dry %.4f half %.4f wet %.4f\\n",
                     dryRms, halfRms, wetRms);
        std::exit(1);
    }
}
} // namespace

int main()
{
    checkGateAttackAndRelease();
    checkGateHold();
    checkParallelCompression();
    std::puts("StrattTrack gate runtime attack/release regression: PASS");
    return 0;
}
