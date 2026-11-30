// SPDX-License-Identifier: MIT
#include "mono_compatibility.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(float a, float b, float tolerance = 1.0e-6f)
{
    return std::fabs(a - b) <= tolerance;
}

int main()
{
    using stratt::dsp::monoCompatibilityTarget;
    using stratt::dsp::applyMonoSideGain;
    using stratt::dsp::smoothMonoSideGain;

    // Off never attenuates Side; Full always removes it.
    assert(near(monoCompatibilityTarget(0.0f, -1.0f, true, 0.5f), 1.0f));
    assert(near(monoCompatibilityTarget(2.0f, 0.8f, false, 0.5f), 0.0f));

    // Auto is transparent above threshold, ramps below it, and reaches mono at rho=-1.
    assert(near(monoCompatibilityTarget(1.0f, -0.25f, true, 0.5f), 1.0f));
    assert(near(monoCompatibilityTarget(1.0f, -0.5f, true, 0.5f), 1.0f));
    assert(near(monoCompatibilityTarget(1.0f, -0.75f, true, 0.5f), 0.5f));
    assert(near(monoCompatibilityTarget(1.0f, -1.0f, true, 0.5f), 0.0f));
    assert(near(monoCompatibilityTarget(1.0f, -1.0f, false, 0.5f), 1.0f));
    assert(near(monoCompatibilityTarget(1.0f, -1.0f, true, 1.0f), 0.0f));

    // Protection engages faster than it releases, preventing threshold chatter/pumping.
    const float engage = 1.0f - std::exp(-1.0f / (0.005f * 48000.0f));
    const float release = 1.0f - std::exp(-1.0f / (0.100f * 48000.0f));
    float safety = 1.0f;
    for (int i = 0; i < 240; ++i)
        safety = smoothMonoSideGain(safety, 0.0f, engage, release);
    assert(safety > 0.36f && safety < 0.38f); // one 5 ms time constant
    const float engaged = safety;
    safety = smoothMonoSideGain(safety, 1.0f, engage, release);
    assert(safety > engaged && safety < 0.38f); // release is deliberately much slower
    for (int i = 0; i < 480000; ++i)
        safety = smoothMonoSideGain(safety, 1.0f, engage, release);
    assert(safety > 0.9995f); // float state converges to within 0.005 dB

    // Side scaling preserves Mid exactly for mono, anti-phase, and asymmetric material.
    const float vectors[][2] = {{1.0f,1.0f},{1.0f,-1.0f},{0.25f,-0.75f},{-0.3f,0.8f}};
    const float gains[] = {0.0f,0.25f,0.5f,1.0f,1.5f};
    for (const auto& vector : vectors) {
        const float originalMid = 0.5f * (vector[0] + vector[1]);
        for (float gain : gains) {
            float left = vector[0], right = vector[1];
            applyMonoSideGain(left, right, gain);
            assert(near(0.5f * (left + right), originalMid));
            assert(near(0.5f * (left - right),
                        0.5f * (vector[0] - vector[1]) * gain));
        }
    }

    std::puts("StrattTrack mono compatibility DSP checks OK");
    return 0;
}
