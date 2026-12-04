// Regression tests for the StrattTrack Input page's DC conditioning stage.
#include "input_conditioning.h"
#include <cassert>
#include <cmath>
#include <cfloat>
#include <limits>

int main() {
    const double rates[] = {8000.0, 44100.0, 48000.0, 96000.0, 192000.0, 384000.0};
    for (double sr : rates) {
        stratt::dsp::InputDcBlocker dc;
        dc.prepare(sr, 2.0);

        // A constant converter offset must decay to numerical silence.
        double tail = 0.0;
        const int dcFrames = static_cast<int>(sr * 2.0);
        for (int i = 0; i < dcFrames; ++i) tail = dc.process(0.125f);
        assert(std::isfinite(tail));
        assert(std::fabs(tail) < 1.0e-5);

        // The 20 Hz lower edge is effectively transparent (less than 0.1 dB).
        dc.reset();
        const int frames = static_cast<int>(sr * 2.0);
        const int start = frames / 2;
        double inputEnergy = 0.0, outputEnergy = 0.0;
        for (int i = 0; i < frames; ++i) {
            const double x = 0.25 * std::sin(2.0 * 3.14159265358979323846 * 20.0 * i / sr);
            const double y = dc.process(static_cast<float>(x));
            assert(std::isfinite(y));
            if (i >= start) {
                inputEnergy += x * x;
                outputEnergy += y * y;
            }
        }
        const double ratio = std::sqrt(outputEnergy / inputEnergy);
        assert(ratio > 0.985 && ratio <= 1.001);

        // A DC step produces a bounded transient and settles without state poison.
        dc.reset();
        for (int i = 0; i < static_cast<int>(sr * 0.5); ++i) {
            const float y = dc.process(0.5f);
            assert(std::isfinite(y));
            assert(std::fabs(y) <= 0.5f);
        }
        assert(std::fabs(dc.process(std::numeric_limits<float>::quiet_NaN())) == 0.0f);
        assert(std::isfinite(dc.process(0.25f)));
        dc.reset();
        assert(dc.process(0.25f) == 0.25f);

        // Extreme alternating finite inputs must never overflow the float output.
        dc.reset();
        for (int i = 0; i < 128; ++i) {
            const float x = (i & 1) ? FLT_MAX : -FLT_MAX;
            const float y = dc.process(x);
            assert(std::isfinite(y));
            assert(std::fabs(y) <= FLT_MAX);
        }
    }
    return 0;
}
