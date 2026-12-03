// Regression tests for shared wavetable initialization and oscillator frequency bounds.
#include "dsp/oscillator.h"

#include <atomic>
#include <cassert>
#include <cmath>
#include <limits>
#include <thread>
#include <vector>

int main()
{
    {
        std::atomic<bool> ok{true};
        std::vector<std::thread> threads;
        for (int t = 0; t < 8; ++t)
        {
            threads.emplace_back([&ok]() {
                mpc::dsp::WavetableSine sine;
                sine.setSampleRate(44100.0);
                sine.setFrequency(440.0f);
                for (int i = 0; i < 1000; ++i)
                {
                    const float value = sine.process();
                    if (!std::isfinite(value)) ok.store(false);
                }
            });
        }
        for (auto& thread : threads) thread.join();
        assert(ok.load());
    }
    {
        mpc::dsp::WavetableSine sine;
        assert(std::fabs(mpc::dsp::WavetableSine::lookup(0.25f) - 1.0f) < 1.0e-5f);
        assert(std::fabs(mpc::dsp::WavetableSine::lookup(0.75f) + 1.0f) < 1.0e-5f);

        sine.setSampleRate(48000.0);
        sine.setFrequency(96000.0f);
        sine.resetPhase();
        sine.process();
        assert(std::fabs(sine.phase() - 0.49f) < 1.0e-6f);

        sine.setFrequency(-440.0f);
        sine.resetPhase();
        sine.process();
        assert(sine.phase() == 0.0f);

        sine.setFrequency(std::numeric_limits<float>::quiet_NaN());
        sine.resetPhase();
        sine.process();
        assert(sine.phase() == 0.0f);

        sine.setFrequency(std::numeric_limits<float>::infinity());
        sine.resetPhase();
        sine.process();
        assert(sine.phase() == 0.0f);

        sine.resetPhase(std::numeric_limits<float>::quiet_NaN());
        assert(sine.phase() == 0.0f);
        assert(std::isfinite(mpc::dsp::WavetableSine::lookup(std::numeric_limits<float>::quiet_NaN())));
    }

    {
        mpc::dsp::PolyBlepOsc osc;
        osc.setSampleRate(48000.0);
        osc.setFrequency(96000.0f);
        osc.resetPhase();
        osc.process();
        assert(std::fabs(osc.phase() - 0.49f) < 1.0e-6f);

        osc.setFrequency(std::numeric_limits<float>::quiet_NaN());
        osc.resetPhase();
        osc.process();
        assert(osc.phase() == 0.0f);

        osc.setFrequency(-440.0f);
        osc.resetPhase();
        osc.process();
        assert(osc.phase() == 0.0f);

        osc.setSampleRate(0.0);
        osc.setFrequency(440.0f);
        osc.resetPhase();
        osc.process();
        assert(std::isfinite(osc.phase()));
    }

    return 0;
}
