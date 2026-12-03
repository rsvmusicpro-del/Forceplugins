// StrattTrack input-stage DC blocker.
// A first-order DC servo with a 2 Hz corner: removes converter/input offset
// before preamp gain and Console7 nonlinear drive, while remaining transparent
// to the audible bass band. Coefficients are prepared off the audio thread.
#pragma once

#include <cmath>

namespace stratt { namespace dsp {

class InputDcBlocker {
public:
    void prepare(double sampleRate, double cutoffHz = 2.0) {
        const double sr = (std::isfinite(sampleRate) && sampleRate >= 8000.0 &&
                           sampleRate <= 384000.0) ? sampleRate : 44100.0;
        const double cutoff = (std::isfinite(cutoffHz) && cutoffHz > 0.0)
                            ? cutoffHz : 2.0;
        const double bounded = cutoff < sr * 0.01 ? cutoff : sr * 0.01;
        pole_ = std::exp(-2.0 * 3.14159265358979323846 * bounded / sr);
        if (!std::isfinite(pole_) || pole_ < 0.0 || pole_ >= 1.0) pole_ = 0.0;
        reset();
    }

    void reset() {
        previousInput_ = 0.0;
        previousOutput_ = 0.0;
    }

    float process(float input) {
        if (!std::isfinite(input)) {
            reset();
            return 0.0f;
        }
        const double x = static_cast<double>(input);
        const double y = x - previousInput_ + pole_ * previousOutput_;
        previousInput_ = x;
        previousOutput_ = std::isfinite(y) ? y : 0.0;
        constexpr double denormalFloor = 1.0e-30;
        if (std::fabs(previousInput_) < denormalFloor) previousInput_ = 0.0;
        if (std::fabs(previousOutput_) < denormalFloor) previousOutput_ = 0.0;
        return std::isfinite(y) ? static_cast<float>(y) : 0.0f;
    }

private:
    double pole_ = 0.0;
    double previousInput_ = 0.0;
    double previousOutput_ = 0.0;
};

}} // namespace stratt::dsp
