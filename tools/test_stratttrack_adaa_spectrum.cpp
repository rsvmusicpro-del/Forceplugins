#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>
#include "circuit_adaa.h"

// Offline reference: evaluate the static transfer at 8x, then apply a
// windowed-sinc reconstruction low-pass before decimating. The half-sample
// reference offset matches first-order ADAA's interval-centred output.
static std::vector<double> highRateReference(std::size_t n, int fundamentalA,
                                              int fundamentalB, double sampleRate,
                                              double amplitudeA, double amplitudeB,
                                              double drive, int model=0) {
    const int oversampling = 8;
    const int taps = 129;
    const int half = taps / 2;
    const std::size_t highCount = n * static_cast<std::size_t>(oversampling);
    const double pi = 3.14159265358979323846;
    const double cutoff = 0.45 / static_cast<double>(oversampling);
    std::vector<double> high(highCount), kernel(taps), result(n);

    for (std::size_t i = 0; i < highCount; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(highCount);
        const double x = amplitudeA * std::sin(2.0 * pi * fundamentalA * t) +
                         amplitudeB * std::sin(2.0 * pi * fundamentalB * t + 0.31);
        high[i] = stratt::dsp::CircuitAdaa::staticTransfer(x, drive, model);
    }

    double kernelSum = 0.0;
    for (int k = 0; k < taps; ++k) {
        const double offset = static_cast<double>(k - half);
        const double arg = 2.0 * cutoff * offset;
        const double sinc = std::fabs(arg) < 1.0e-14
            ? 1.0 : std::sin(pi * arg) / (pi * arg);
        const double window = 0.42 +
            0.5 * std::cos(pi * offset / half) +
            0.08 * std::cos(2.0 * pi * offset / half);
        kernel[k] = 2.0 * cutoff * sinc * window;
        kernelSum += kernel[k];
    }
    for (int k = 0; k < taps; ++k) kernel[k] /= kernelSum;

    for (std::size_t i = 0; i < n; ++i) {
        // Compensate FIR group delay and centre the reference half a base-rate
        // sample earlier, as required by the ADAA interval average.
        const long long centre = static_cast<long long>(i * oversampling) -
                                 oversampling / 2 + half;
        double sum = 0.0;
        for (int k = 0; k < taps; ++k) {
            long long index = (centre - k) % static_cast<long long>(highCount);
            if (index < 0) index += static_cast<long long>(highCount);
            sum += kernel[k] * high[static_cast<std::size_t>(index)];
        }
        result[i] = sum;
    }
    (void)sampleRate; // documents the physical-rate sweep; the reference is normalized-rate.
    return result;
}

static double spectralError(const std::vector<std::complex<double> > &actual,
                            const std::vector<std::complex<double> > &reference) {
    double error = 0.0, energy = 0.0;
    for (std::size_t k = 0; k < actual.size(); ++k) {
        const double a = std::abs(actual[k]);
        const double r = std::abs(reference[k]);
        const double weight = (k == 0 || k + 1 == actual.size()) ? 1.0 : 2.0;
        const double delta = a - r;
        error += weight * delta * delta;
        energy += weight * r * r;
    }
    return error / std::max(energy, 1.0e-30);
}

static void fft(std::vector<std::complex<double> > &a) {
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    const double pi = 3.14159265358979323846;
    for (std::size_t len = 2; len <= n; len <<= 1) {
        const double angle = -2.0 * pi / static_cast<double>(len);
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (std::size_t i = 0; i < n; i += len) {
            std::complex<double> w(1.0, 0.0);
            for (std::size_t j = 0; j < len / 2; ++j) {
                const std::complex<double> u = a[i + j];
                const std::complex<double> v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

static bool runCase(double sampleRate, int binA, int binB, double maxErrorRatio, int model=0) {
    const std::size_t n = 4096;
    const double pi = 3.14159265358979323846;
    const double amplitudeA = 2.2, amplitudeB = 1.6, drive = 0.8;
    std::vector<std::complex<double> > naive(n), adaa(n), referenceSpectrum(n);
    std::vector<double> reference = highRateReference(
        n, binA, binB, sampleRate, amplitudeA, amplitudeB, drive, model);

    stratt::dsp::CircuitAdaa stage;
    const double previous = amplitudeA * std::sin(-2.0 * pi * binA / n) +
                            amplitudeB * std::sin(-2.0 * pi * binB / n + 0.31);
    stage.process(static_cast<float>(previous), static_cast<float>(drive), static_cast<float>(model));

    for (std::size_t i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(n);
        const double x = amplitudeA * std::sin(2.0 * pi * binA * t) +
                         amplitudeB * std::sin(2.0 * pi * binB * t + 0.31);
        const double shaped = stratt::dsp::CircuitAdaa::staticTransfer(x, drive, model);
        const double antialiased = stage.process(static_cast<float>(x), static_cast<float>(drive), static_cast<float>(model));
        if (!std::isfinite(shaped) || !std::isfinite(antialiased)) return false;
        naive[i] = std::complex<double>(shaped, 0.0);
        adaa[i] = std::complex<double>(antialiased, 0.0);
        referenceSpectrum[i] = std::complex<double>(reference[i], 0.0);
    }

    fft(naive);
    fft(adaa);
    fft(referenceSpectrum);
    const double naiveError = spectralError(naive, referenceSpectrum);
    const double adaaError = spectralError(adaa, referenceSpectrum);
    const double ratio = adaaError / std::max(naiveError, 1.0e-30);
    std::printf("model %d | %5.0f Hz input-rate | %5.0f + %5.0f Hz tones | naive %.6g | ADAA %.6g | ratio %.3f\n",
                model, sampleRate, sampleRate * binA / n, sampleRate * binB / n,
                naiveError, adaaError, ratio);
    // The Klon-style profile deliberately retains a large linear blend. Its
    // naive baseline is already exceptionally close to the continuous reference,
    // so the ratio becomes misleading; bound its absolute normalized error instead.
    return std::isfinite(ratio) && (model==2 ? adaaError < 2.0e-4 : ratio < maxErrorRatio);
}

int main() {
    // Two-tone intermodulation produces non-harmonic products, unlike the
    // old single-tone test whose "non-harmonic" bins excluded the very bins
    // where coherent harmonic aliases fold. The first sweep holds normalized
    // frequencies constant to compare the discrete-time algorithm itself.
    const double sampleRates[] = {44100.0, 48000.0, 96000.0};
    for (double sampleRate : sampleRates) {
        if (!runCase(sampleRate, 173, 257, 0.95)) return 1;
        if (!runCase(sampleRate, 701, 997, 0.80)) return 2;
    }

    // Every circuit family is checked against the same independent 8x band-limited reference.
    for(int model=1;model<6;++model)
        if(!runCase(48000.0,173,257,0.95,model)) return 5;

    // A second sweep holds the *physical* input tones near 7.6 and 10.7 kHz.
    // Coherent FFT bins are selected independently at each rate. This catches
    // accidental sample-rate coupling while retaining a meaningful Nyquist
    // and alias-energy comparison across the actual operating-rate range.
    const double physicalRates[] = {44100.0, 48000.0, 88200.0, 96000.0, 192000.0};
    const double toneAHz = 7600.0, toneBHz = 10700.0;
    const std::size_t fftSize = 4096;
    for (double sampleRate : physicalRates) {
        const int binA = static_cast<int>(std::lround(toneAHz * fftSize / sampleRate));
        const int binB = static_cast<int>(std::lround(toneBHz * fftSize / sampleRate));
        if (binA <= 0 || binB <= binA || binB >= static_cast<int>(fftSize / 2)) return 3;
        if (!runCase(sampleRate, binA, binB, 0.95)) return 4;
    }

    std::puts("StrattTrack ADAA spectral comparison against 8x band-limited reference OK");
    return 0;
}
