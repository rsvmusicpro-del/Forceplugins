// Regression coverage for EQ/colour controls above the digital Nyquist design margin.
#include "../plugins/StrattTrack/src/StrattTrack.cpp"
#include <cmath>
#include <cstdio>

static bool transparent(Biquad& filter) {
    for (int i = 0; i < 2048; ++i) {
        const float x = 0.6f * static_cast<float>(std::sin(0.173 * i));
        if (filter.run(x) != x) return false;
    }
    return true;
}

int main() {
    // EQ2 graphic bands above Nyquist must bypass instead of bunching
    // multiple upper bands at the 0.49 Fs clamp (3.92 kHz at 8 kHz Fs).
    Biquad eq2Unavailable;
    eq2Unavailable.bell(8000.0f, 16000.0f, 0.707f, 12.0f);
    if (!transparent(eq2Unavailable)) return 12;

    // A representable 20 kHz EQ2 band remains active at 44.1 kHz.
    Biquad eq2Active;
    eq2Active.bell(44100.0f, 20000.0f, 0.707f, 6.0f);
    double eq2Input = 0.0, eq2Output = 0.0;
    for (int i = 0; i < 44100; ++i) {
        const float x = 0.1f * static_cast<float>(std::sin(2.0 * kPi * 20000.0 * i / 44100.0));
        const float y = eq2Active.run(x);
        if (!std::isfinite(y)) return 13;
        if (i >= 22050) { eq2Input += x * x; eq2Output += y * y; }
    }
    const double eq2Gain = std::sqrt(eq2Output / eq2Input);
    if (std::fabs(eq2Gain - std::pow(10.0, 6.0 / 20.0)) > 0.12) return 14;

    Biquad eq2Transition;
    eq2Transition.bell(8000.0f, 16000.0f, 0.707f, 6.0f);
    if (!transparent(eq2Transition)) return 15;
    eq2Transition.bell(44100.0f, 16000.0f, 0.707f, 6.0f);
    Biquad eq2Fresh;
    eq2Fresh.bell(44100.0f, 16000.0f, 0.707f, 6.0f);
    for (int i = 0; i < 2048; ++i) {
        const float x = 0.2f * static_cast<float>(std::sin(0.127 * i));
        if (eq2Transition.run(x) != eq2Fresh.run(x)) return 16;
    }

    // At 8 kHz, the 10 kHz Warmth high shelf and 16 kHz Pultec boost
    // are not representable: neither may be clamped into the audible band.
    Biquad warmthHigh;
    warmthHigh.shelf(8000.0f, 10000.0f, -1.25f, true);
    if (!transparent(warmthHigh)) return 1;

    Biquad pultecBoost;
    pultecBoost.resonantBoost(8000.0f, 16000.0f, 1.0f, 12.0f);
    if (!transparent(pultecBoost)) return 2;

    // Pultec HF attenuation, Valve shading and Velvet shading must also
    // become neutral when their selected/nominal corner is above 0.49 Fs.
    if (nyquistSafeLowpassAlpha(8000.0f, 20000.0f) != 1.0f) return 3;
    if (nyquistSafeLowpassAlpha(8000.0f, 18000.0f) != 1.0f) return 4;
    if (nyquistSafeLowpassAlpha(8000.0f, 13500.0f) != 1.0f) return 5;
    if (!(nyquistSafeLowpassAlpha(44100.0f, 18000.0f) < 1.0f)) return 6;
    if (!(nyquistSafeLowpassAlpha(44100.0f, 13500.0f) < 1.0f)) return 7;

    // Representable Pultec HF boost remains active with its requested centre gain.
    Biquad activeBoost;
    activeBoost.resonantBoost(44100.0f, 16000.0f, 1.0f, 6.0f);
    double inputEnergy = 0.0, outputEnergy = 0.0;
    for (int i = 0; i < 44100; ++i) {
        const float x = 0.2f * static_cast<float>(std::sin(2.0 * kPi * 16000.0 * i / 44100.0));
        const float y = activeBoost.run(x);
        if (!std::isfinite(y)) return 8;
        if (i >= 22050) { inputEnergy += x * x; outputEnergy += y * y; }
    }
    const double gain = std::sqrt(outputEnergy / inputEnergy);
    if (std::fabs(gain - std::pow(10.0, 6.0 / 20.0)) > 0.025) return 9;

    // Crossing from unavailable to available must not leak stale filter memory.
    Biquad transition;
    transition.shelf(8000.0f, 10000.0f, -3.0f, true);
    if (!transparent(transition)) return 10;
    transition.shelf(44100.0f, 10000.0f, -3.0f, true);
    Biquad fresh;
    fresh.shelf(44100.0f, 10000.0f, -3.0f, true);
    for (int i = 0; i < 2048; ++i) {
        const float x = 0.4f * static_cast<float>(std::sin(0.113 * i));
        if (transition.run(x) != fresh.run(x)) return 11;
    }

    std::puts("StrattTrack EQ/colour near-Nyquist bypass and recovery checks passed");
    return 0;
}
