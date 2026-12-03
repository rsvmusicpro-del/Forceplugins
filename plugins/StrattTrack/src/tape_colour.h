// Tape colour: bounded magnetic-style saturation, hysteresis memory and head-loss shading.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"

namespace stratt { namespace dsp {

class TapeColour {
public:
    void prepare(float sampleRate) {
        const float sr = (std::isfinite(sampleRate) && sampleRate >= 8000.0f)
            ? sampleRate : 44100.0f;
        memoryAlpha_ = 1.0f - std::exp(-1.0f / (0.0025f * sr));
        hfAlpha_ = 1.0f - std::exp(-2.0f * 3.14159265358979323846f * 15500.0f / sr);
        headAlpha_ = 1.0f - std::exp(-2.0f * 3.14159265358979323846f * 110.0f / sr);
        reset();
    }

    void reset() {
        magnetisation_ = 0.0f;
        hfState_ = 0.0f;
        headState_ = 0.0f;
    }

    float process(float input, float amount) {
        if (!std::isfinite(input)) {
            reset();
            return 0.0f;
        }
        amount = std::isfinite(amount)
            ? std::max(0.0f, std::min(1.0f, amount)) : 0.0f;
        if (amount <= 1.0e-6f) {
            reset();
            return input;
        }

        // Calibrated drive rises with amount; feedback models short magnetic
        // memory without an unstable recursive feedback loop.
        const float drive = 1.0f + 3.0f * amount;
        const float bounded = std::max(-3.0f, std::min(3.0f,
            input * drive + magnetisation_ * (0.10f * amount)));
        const float shaped = softSaturate(bounded) / drive;
        magnetisation_ = flushDenormal(magnetisation_ + memoryAlpha_ * (shaped - magnetisation_));
        if (!std::isfinite(magnetisation_)) magnetisation_ = 0.0f;

        // Playback-head loss and a restrained low-frequency head bump.
        hfState_ = flushDenormal(hfState_ + hfAlpha_ * (shaped - hfState_));
        headState_ = flushDenormal(headState_ + headAlpha_ * (input - headState_));
        const float output = hfState_ + headState_ * (0.025f * amount);
        return std::isfinite(output) ? flushDenormal(output) : input;
    }

private:
    // Odd, monotonic rational soft-knee: unity small-signal slope and a flat
    // tangent at +/-3, with no per-sample tanh/exp calls.
    static float softSaturate(float x) {
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    float memoryAlpha_ = 0.0f;
    float hfAlpha_ = 1.0f;
    float headAlpha_ = 0.0f;
    float magnetisation_ = 0.0f;
    float hfState_ = 0.0f;
    float headState_ = 0.0f;
};

}} // namespace stratt::dsp
