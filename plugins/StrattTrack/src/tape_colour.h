// Tape colour: bounded magnetic-style saturation, hysteresis memory and head-loss shading.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"

namespace stratt { namespace dsp {

class TapeColour {
public:
    // Exact coefficient for y[n] = alpha*x[n] + (1-alpha)*y[n-1].
    // Solve the digital -3 dB condition instead of using an analog pole
    // approximation, which shifts the 15.5 kHz head-loss corner upward.
    static float lowpassAlpha(float sampleRate, float cutoff) {
        if (!std::isfinite(sampleRate) || sampleRate <= 0.0f ||
            !std::isfinite(cutoff) || cutoff <= 0.0f)
            return 1.0f;
        if (cutoff >= 0.49f * sampleRate) return 1.0f;
        const double omega = 2.0 * 3.14159265358979323846 *
                             static_cast<double>(cutoff) /
                             static_cast<double>(sampleRate);
        const double d = 1.0 - std::cos(omega);
        const double alpha = std::sqrt(d*d + 2.0*d) - d;
        return std::isfinite(alpha)
            ? static_cast<float>(std::max(0.0, std::min(1.0, alpha)))
            : 1.0f;
    }

    void prepare(float sampleRate) {
        const float sr = (std::isfinite(sampleRate) && sampleRate >= 8000.0f)
            ? sampleRate : 44100.0f;
        memoryAlpha_ = 1.0f - std::exp(-1.0f / (0.0025f * sr));
        // Match the exact digital -3 dB corner of the one-pole recurrence.
        // The analog exp approximation shifts the 15.5 kHz head-loss corner
        // upward substantially at 44.1/48 kHz, changing the intended tape tilt.
        hfAlpha_ = lowpassAlpha(sr, 15500.0f);
        headAlpha_ = lowpassAlpha(sr, 110.0f);
        reset();
    }

    void reset() {
        active_ = false;
        magnetisation_ = 0.0f;
        hfState_ = 0.0f;
        headState_ = 0.0f;
        previousRaw_ = 0.0f;
        hasPreviousRaw_ = false;
    }

    float process(float input, float amount) {
        if (!std::isfinite(input)) {
            reset();
            return 0.0f;
        }
        amount = std::isfinite(amount)
            ? std::max(0.0f, std::min(1.0f, amount)) : 0.0f;
        if (amount <= 1.0e-6f) {
            // Clear the colour memory once on the active-to-bypass edge. The
            // bypassed steady state is already zero, so resetting every sample
            // only repeats stores without changing the signal or transition.
            if (active_) reset();
            return input;
        }
        active_ = true;

        // Calibrated drive rises with amount; feedback models short magnetic
        // memory without an unstable recursive feedback loop.
        const float drive = 1.0f + 3.0f * amount;
        const double driven = static_cast<double>(input) * drive +
                              static_cast<double>(magnetisation_) * (0.10 * amount);
        const float raw = static_cast<float>(std::max(-64.0, std::min(64.0, driven)));

        // First-order ADAA integrates the complete clipped rational transfer,
        // including its flat continuation outside +/-3. Subtract the matching
        // interval-average identity and restore the current sample so the clean
        // programme path does not acquire ADAA's half-sample phase shift.
        const double previous = hasPreviousRaw_ ? previousRaw_ : raw;
        const double midpoint = 0.5 * (static_cast<double>(raw) + previous);
        const double antialiased = staticAdaa(raw, previous);
        const float residual = static_cast<float>(antialiased - midpoint);
        const float shaped = (raw + residual) / drive;
        previousRaw_ = flushDenormal(raw);
        hasPreviousRaw_ = !(raw != 0.0f && previousRaw_ == 0.0f);

        magnetisation_ = flushDenormal(magnetisation_ + memoryAlpha_ * (shaped - magnetisation_));
        if (!std::isfinite(magnetisation_)) magnetisation_ = 0.0f;

        // Playback-head loss and a restrained low-frequency head bump.
        hfState_ = flushDenormal(hfState_ + hfAlpha_ * (shaped - hfState_));
        headState_ = flushDenormal(headState_ + headAlpha_ * (input - headState_));
        const float output = hfState_ + headState_ * (0.025f * amount);
        return std::isfinite(output) ? flushDenormal(output) : input;
    }

    // Public static reference seams keep the nonlinear transfer independently
    // testable without involving the stateful magnetic-memory approximation.
    static double staticTransfer(double x) {
        const double bounded = std::max(-3.0, std::min(3.0, x));
        const double x2 = bounded * bounded;
        return bounded * (27.0 + x2) / (27.0 + 9.0 * x2);
    }

    static double staticAdaa(double current, double previous) {
        const double delta = current - previous;
        const double scale = std::max(1.0, std::max(std::fabs(current), std::fabs(previous)));
        if (std::fabs(delta) <= 1.0e-7 * scale)
            return staticTransfer(0.5 * (current + previous));
        return (staticPrimitive(current) - staticPrimitive(previous)) / delta;
    }

private:
    // Integral of x(27+x^2)/(27+9x^2), with the transfer held at +/-1
    // outside +/-3. The logarithm is range-reduced and evaluated with a
    // short atanh series: no per-sample libm log call in the audio callback.
    static double fastLogOnePlus(double z) {
        // Here z is in [0,3], so one explicit range-reduction step is enough.
        double mantissa = 1.0 + z;
        int exponent = 0;
        if (mantissa >= 2.0) { mantissa *= 0.5; exponent = 1; }
        const double t = (mantissa - 1.0) / (mantissa + 1.0);
        const double t2 = t * t;
        const double logMantissa = 2.0 * t *
            (1.0 + t2 * (1.0 / 3.0 + t2 * (1.0 / 5.0 +
             t2 * (1.0 / 7.0 + t2 * (1.0 / 9.0 +
             t2 * (1.0 / 11.0 + t2 * (1.0 / 13.0)))))));
        return static_cast<double>(exponent) * 0.69314718055994530942 + logMantissa;
    }

    static double staticPrimitive(double x) {
        const double a = std::fabs(x);
        const double edge = 0.5 + (4.0 / 3.0) * 1.38629436111989061884;
        if (a >= 3.0) return edge + (a - 3.0);
        return (a * a) / 18.0 + (4.0 / 3.0) * fastLogOnePlus((a * a) / 3.0);
    }

    float memoryAlpha_ = 0.0f;
    float hfAlpha_ = 1.0f;
    float headAlpha_ = 0.0f;
    float magnetisation_ = 0.0f;
    float hfState_ = 0.0f;
    float headState_ = 0.0f;
    float previousRaw_ = 0.0f;
    bool hasPreviousRaw_ = false;
    bool active_ = false;
};

}} // namespace stratt::dsp
