// SPDX-License-Identifier: MIT
#include "mono_compatibility.h"
#include "dsp_summing.h"
#include <cstdint>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <initializer_list>

static bool near(float a, float b, float tolerance = 1.0e-6f)
{
    return std::fabs(a - b) <= tolerance;
}

int main()
{
    using stratt::dsp::monoCompatibilityTarget;
    using stratt::dsp::normalizedCorrelation;
    using stratt::dsp::correlationSideGain;
    using stratt::dsp::applyMonoSideGain;
    using stratt::dsp::smoothMonoSideGain;

    // The general Correlation control uses a smooth knee: mild negative rho
    // is preserved, severe anti-correlation receives progressively more Side reduction.
    assert(near(correlationSideGain(0.25f,1.0f),1.0f));
    assert(near(correlationSideGain(-0.15f,1.0f),1.0f));
    assert(correlationSideGain(-0.25f,1.0f)>0.94f);
    assert(near(correlationSideGain(-0.525f,1.0f),0.5f));
    assert(near(correlationSideGain(-0.90f,1.0f),0.0f));
    assert(near(correlationSideGain(-1.0f,0.5f),0.5f));
    assert(near(correlationSideGain(-1.0f,0.0f),1.0f));
    assert(near(correlationSideGain(std::numeric_limits<float>::quiet_NaN(),1.0f),1.0f));

    // Width expansion is covariance-bounded: it may widen positive-correlation
    // material, but cannot create a new negative L/R covariance. Narrowing is
    // unchanged and neutral/quiet/invalid detector cases remain well-defined.
    using stratt::dsp::monoSafeWidthGain;
    assert(near(monoSafeWidthGain(0.5f,1.0f,1.0f,0.0f,1.0e-9f),0.5f));
    assert(near(monoSafeWidthGain(1.0f,1.0f,1.0f,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,0.5f,1.0e-9f),std::sqrt(3.0f),2.0e-6f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,-0.5f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,-1.0f,1.0e-9f),1.0f));
    // Joint multiband imager guard: all three shaped Side bands are checked
    // after recombination. Expansion may reach the Mid-power boundary for
    // correlated content, but must not worsen Side-dominant source material.
    using stratt::dsp::imagerBandSafetyGain;
    assert(near(imagerBandSafetyGain(1.0f,0.25f,0.50f,1.0e-9f),1.0f));
    assert(near(imagerBandSafetyGain(1.0f,0.25f,2.0f,1.0e-9f),std::sqrt(0.5f),2.0e-6f));
    assert(near(imagerBandSafetyGain(0.25f,1.0f,2.0f,1.0e-9f),std::sqrt(0.5f),2.0e-6f));
    assert(near(imagerBandSafetyGain(0.25f,1.0f,0.50f,1.0e-9f),1.0f));
    assert(near(imagerBandSafetyGain(0.0f,0.0f,0.0f,1.0e-9f),1.0f));
    assert(near(imagerBandSafetyGain(std::numeric_limits<float>::quiet_NaN(),1.0f,2.0f,1.0e-9f),1.0f));
    assert(near(imagerBandSafetyGain(1.0f,-1.0f,2.0f,1.0e-9f),1.0f));
    assert(near(imagerBandSafetyGain(1.0f,0.0f,std::numeric_limits<float>::infinity(),1.0e-9f),1.0f));
    // Cross-band regression: 80 Hz anti-phase Side survives the finite-slope
    // Bass Mono filter, while 1 kHz Mid dominates the HP-only correlation view.
    // The full-band covariance is already negative, so expansion must remain
    // unity and must not make that existing negative covariance worse.
    const float hpOnlyGain=monoSafeWidthGain(2.0f,0.05369662f,0.05369662f,0.03628483f,1.0e-9f);
    const float fullBandGain=monoSafeWidthGain(2.0f,0.09778149f,0.09778149f,-0.00778149f,1.0e-9f);
    assert(near(hpOnlyGain,2.0f));
    assert(near(fullBandGain,1.0f));
    const double inputCovariance=-0.00778149;
    const double outputCovariance=0.045-fullBandGain*fullBandGain*0.05278149;
    assert(outputCovariance>=inputCovariance-1.0e-8);
    assert(near(monoSafeWidthGain(2.0f,4.0f,1.0f,1.0f,1.0e-9f),std::sqrt(7.0/3.0),2.0e-6f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,0.0f,2.0f),2.0f));
    assert(near(monoSafeWidthGain(2.0f,0.0f,0.0f,0.0f,1.0e-9f),2.0f));
    // A quiet-window shortcut must not hide an impossible covariance matrix.
    // These values are all below the activity floor, but |cross| exceeds the
    // maximum physically possible sqrt(powerL * powerR); fail closed to unity.
    assert(near(monoSafeWidthGain(2.0f,1.0e-12f,1.0e-12f,2.0e-12f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0e-12f,1.0e-12f,-2.0e-12f,1.0e-9f),1.0f));
    // Near-mono but nonzero Side must still be bounded even below the
    // detector activity floor. Mid=1.1e-9, Side=0.9e-9: 200% would
    // reverse covariance; the exact safe ceiling is sqrt(1.1/0.9).
    const float nearMonoGain=monoSafeWidthGain(2.0f,2.0e-9f,2.0e-9f,2.0e-10f,1.0e-9f);
    const double nearMonoOutputCovariance=1.1e-9-
        static_cast<double>(nearMonoGain)*nearMonoGain*0.9e-9;
    assert(nearMonoGain>1.0f && nearMonoGain<1.2f);
    assert(nearMonoOutputCovariance>=-1.0e-15);
    // A one-sided signal is active, not a quiet stereo window. Widening a
    // silent-left / active-right input at 200% would create negative covariance.
    assert(near(monoSafeWidthGain(2.0f,0.0f,1.0f,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0e-12f,1.0f,0.0f,1.0e-9f),1.0f));
    // A genuinely silent stereo window remains neutral; corrupted detector state
    // must fail closed rather than allowing requested stereo expansion.
    const float qnan=std::numeric_limits<float>::quiet_NaN();
    const float pinf=std::numeric_limits<float>::infinity();
    assert(near(monoSafeWidthGain(2.0f,qnan,1.0f,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,pinf,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,qnan,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,-1.0f,1.0f,0.0f,1.0e-9f),1.0f));
    assert(near(monoSafeWidthGain(2.0f,1.0f,1.0f,0.0f,-1.0f),1.0f));
    assert(near(monoSafeWidthGain(std::numeric_limits<float>::quiet_NaN(),1.0f,1.0f,0.5f,1.0e-9f),1.0f));
    for (float pl : {0.25f,1.0f,4.0f}) {
        for (float pr : {0.25f,1.0f,4.0f}) {
            const float limit=std::sqrt(pl*pr);
            for (float fraction : {-0.95f,-0.5f,0.0f,0.25f,0.75f,0.95f}) {
                const float cross=fraction*limit;
                const float gain=monoSafeWidthGain(2.0f,pl,pr,cross,1.0e-9f);
                const double midPower=0.25*(static_cast<double>(pl)+pr+2.0*cross);
                const double sidePower=0.25*(static_cast<double>(pl)+pr-2.0*cross);
                const double inputCovariance=cross;
                const double outputCovariance=midPower-gain*gain*sidePower;
                if(inputCovariance>=0.0) assert(outputCovariance>=-2.0e-6);
                else assert(outputCovariance>=inputCovariance-2.0e-6);
                assert(gain>=1.0f && gain<=2.0f);
            }
        }
    }

    // Correlation estimation is scale-invariant, bounded and quiet/invalid-safe.
    assert(near(normalizedCorrelation(-0.5f,1.0f,1.0f,1.0e-9f),-0.5f));
    assert(near(normalizedCorrelation(-0.5e-6f,1.0e-6f,1.0e-6f,1.0e-9f),-0.5f));
    // Large but finite power values must not overflow an intermediate float product.
    assert(near(normalizedCorrelation(5.0e29f,1.0e30f,1.0e30f,1.0e-9f),0.5f));
    // Asymmetric channel powers retain the normalized coefficient in double precision.
    assert(near(normalizedCorrelation(-1.5e20f,1.0e20f,9.0e20f,1.0e-9f),-0.5f));
    assert(near(normalizedCorrelation(0.0f,1.0f,1.0f,1.0e-9f),0.0f));
    assert(near(normalizedCorrelation(2.0f,1.0f,1.0f,1.0e-9f),1.0f));
    assert(near(normalizedCorrelation(-2.0f,1.0f,1.0f,1.0e-9f),-1.0f));
    assert(near(normalizedCorrelation(1.0f,0.0f,1.0f,1.0e-9f),0.0f));
    assert(near(normalizedCorrelation(1.0f,1.0e-12f,1.0f,1.0e-9f),0.0f));
    // Mean-square powers are non-negative by definition; an invalid floor or
    // negative channel power must never produce a plausible-looking rho.
    assert(near(normalizedCorrelation(0.5f,1.0f,1.0f,-1.0f),0.0f));
    assert(near(normalizedCorrelation(0.5f,-1.0f,-1.0f,-2.0f),0.0f));
    assert(near(normalizedCorrelation(0.5f,0.0f,1.0f,0.0f),0.0f));
    assert(near(normalizedCorrelation(-0.5f,1.0f,1.0f,0.0f),-0.5f));
    assert(near(normalizedCorrelation(std::numeric_limits<float>::quiet_NaN(),1.0f,1.0f,1.0e-9f),0.0f));
    assert(near(normalizedCorrelation(1.0f,std::numeric_limits<float>::infinity(),1.0f,1.0e-9f),0.0f));

    // A low-band anti-phase component must not be used as the upper-band
    // correlation decision; Bass Mono owns that low-frequency fold-down.
    const float upperBandRho=normalizedCorrelation(0.8f,1.0f,1.0f,1.0e-9f);
    assert(upperBandRho>0.0f && near(correlationSideGain(upperBandRho,1.0f),1.0f));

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

    // Auto and Full split attenuation around downstream colour/output stages.
    // The product remains the detector's target (not target squared), while
    // Off bypasses both stages exactly.
    using stratt::dsp::monoCompatibilityStageGain;
    assert(near(monoCompatibilityStageGain(0.0f,0.25f),1.0f));
    assert(near(monoCompatibilityStageGain(1.0f,0.25f) *
                monoCompatibilityStageGain(1.0f,0.25f),0.25f));
    assert(near(monoCompatibilityStageGain(2.0f,0.0f),0.0f));
    assert(near(monoCompatibilityStageGain(1.0f,
                std::numeric_limits<float>::quiet_NaN()),1.0f));

    // Correlation Side control uses an 8 ms attack / 120 ms release so the
    // soft-knee detector does not flutter around its transition region.
    const float corrEngage=1.0f-std::exp(-1.0f/(0.008f*48000.0f));
    const float corrRelease=1.0f-std::exp(-1.0f/(0.120f*48000.0f));
    float corrGain=1.0f;
    for(int i=0;i<384;++i) corrGain=smoothMonoSideGain(corrGain,0.0f,corrEngage,corrRelease);
    assert(corrGain>0.36f && corrGain<0.38f);
    const float corrEngaged=corrGain;
    corrGain=smoothMonoSideGain(corrGain,1.0f,corrEngage,corrRelease);
    assert(corrGain>corrEngaged && corrGain<0.38f);

    // Protection engages faster than it releases, preventing threshold chatter/pumping.
    const float engage = 1.0f - std::exp(-1.0f / (0.005f * 48000.0f));
    const float release = 1.0f - std::exp(-1.0f / (0.100f * 48000.0f));
    // Corrupted detector state/targets and malformed coefficients fail safely:
    // no NaN, overshoot, or negative Side gain may escape the smoothing helper.
    const float nan=std::numeric_limits<float>::quiet_NaN();
    const float inf=std::numeric_limits<float>::infinity();
    assert(std::isfinite(smoothMonoSideGain(nan,0.0f,engage,release)));
    assert(smoothMonoSideGain(nan,0.0f,engage,release)<1.0f);
    assert(smoothMonoSideGain(0.5f,nan,engage,release)>0.5f);
    assert(near(smoothMonoSideGain(1.0f,0.0f,nan,release),1.0f));
    assert(near(smoothMonoSideGain(1.0f,0.0f,inf,release),1.0f));
    assert(near(smoothMonoSideGain(1.5f,-1.0f,1.0f,1.0f),0.0f));
    assert(near(smoothMonoSideGain(-1.0f,2.0f,1.0f,1.0f),1.0f));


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

    // Invalid samples are contained at the shared M/S boundary; invalid gain
    // falls back to transparent unity while valid width remains allowed to 200%.
    {
        const float qnan=std::numeric_limits<float>::quiet_NaN();
        const float pinf=std::numeric_limits<float>::infinity();
        float left=qnan,right=1.0f;
        applyMonoSideGain(left,right,1.0f);
        assert(near(left,0.0f) && near(right,1.0f));
        left=-1.0f; right=pinf;
        applyMonoSideGain(left,right,0.0f);
        assert(near(left,-0.5f) && near(right,-0.5f));
        left=0.25f; right=-0.75f;
        applyMonoSideGain(left,right,qnan);
        assert(near(left,0.25f) && near(right,-0.75f));
        left=0.25f; right=-0.75f;
        applyMonoSideGain(left,right,pinf);
        assert(near(left,0.25f) && near(right,-0.75f));
        left=1.0f; right=-1.0f;
        applyMonoSideGain(left,right,4.0f);
        assert(near(left,2.0f) && near(right,-2.0f));
    }

    // Regression: nearly identical channels expose cancellation in the final
    // L-R matrix. Compare every output against a double-precision reference.
    for (int exponent = -20; exponent <= 20; ++exponent) {
        const float base = std::ldexp(0.75f, exponent);
        for (int step = 0; step < 3; ++step) {
            const float leftIn = step == 0 ? base : -base;
            const float rightIn = std::nextafter(leftIn,
                step == 2 ? -std::numeric_limits<float>::infinity()
                          : std::numeric_limits<float>::infinity());
            for (float gain : {0.0f, 0.125f, 0.5f, 1.0f}) {
                const double mid = 0.5 * (static_cast<double>(leftIn) + rightIn);
                const double side = 0.5 * (static_cast<double>(leftIn) - rightIn) * gain;
                const float expectedL = static_cast<float>(mid + side);
                const float expectedR = static_cast<float>(mid - side);
                float left = leftIn, right = rightIn;
                applyMonoSideGain(left, right, gain);
                assert(left == expectedL && right == expectedR);
            }
        }
    }


    // Output balance is downstream of the Imager and can recreate Side even
    // from a mono source. The final Full-mode guard must collapse that Side
    // without changing the post-balance Mid level.
    {
        const float balance = 0.5f;
        float left = std::cos(balance * 3.14159265358979323846f * 0.25f);
        float right = 1.0f;
        const float expectedMid = 0.5f * (left + right);
        assert(std::fabs(left - right) > 0.01f);
        applyMonoSideGain(left, right, 0.0f);
        assert(near(left, expectedMid));
        assert(near(right, expectedMid));
        assert(near(left - right, 0.0f));
    }
    // During the smoothed Full transition, partial Side reduction must still
    // preserve the output-balance Mid component exactly.
    {
        const float balance = -0.65f;
        for (float gain : {0.0f, 0.125f, 0.5f, 0.875f, 1.0f}) {
            float left = 1.0f;
            float right = std::cos(-balance * 3.14159265358979323846f * 0.25f);
            const float mid = 0.5f * (left + right);
            const float side = 0.5f * (left - right);
            applyMonoSideGain(left, right, gain);
            assert(near(0.5f * (left + right), mid));
            assert(near(0.5f * (left - right), side * gain));
        }
    }

    // Mono doubler: a decorrelated Side widens stereo, while L/R folding
    // returns the original Mid at unity for every supported sample rate.
    const double rates[]={8000.0,44100.0,48000.0,96000.0,192000.0,384000.0};
    for(double sr:rates) {
        stratt::dsp::StereoDoubler doubler;
        doubler.prepare(sr);
        const int frames=static_cast<int>(sr*0.5);
        double inputPower=0.0,sidePower=0.0,leftPower=0.0,rightPower=0.0,cross=0.0,monoPower=0.0;
        std::uint32_t noise=0x6d2b79f5u;
        for(int i=0;i<frames;++i) {
            noise^=noise<<13; noise^=noise>>17; noise^=noise<<5;
            const float mid=(static_cast<float>(noise)/2147483648.0f-1.0f)*0.25f;
            const float side=doubler.process(mid);
            float left=0.0f,right=0.0f;
            stratt::dsp::decodeMidSide(mid,side,left,right);
            const float folded=stratt::dsp::monoFoldDown(left,right);
            assert(std::isfinite(side)&&std::isfinite(left)&&std::isfinite(right));
            assert(std::fabs(folded-mid)<2.0e-7f);
            inputPower+=static_cast<double>(mid)*mid;
            sidePower+=static_cast<double>(side)*side;
            leftPower+=static_cast<double>(left)*left;
            rightPower+=static_cast<double>(right)*right;
            cross+=static_cast<double>(left)*right;
            monoPower+=static_cast<double>(folded)*folded;
        }
        const double inputRms=std::sqrt(inputPower/frames);
        const double sideRms=std::sqrt(sidePower/frames);
        const double rho=cross/std::sqrt(leftPower*rightPower);
        assert(inputRms>0.01);
        assert(sideRms>inputRms*0.08);
        assert(rho<0.99);
        assert(std::fabs(std::sqrt(monoPower/frames)-inputRms)<1.0e-7);
    }

    // At 40 Hz the generated Side remains strongly attenuated.
    {
        stratt::dsp::StereoDoubler doubler;
        doubler.prepare(44100.0);
        double inputPower=0.0,sidePower=0.0;
        for(int i=0;i<44100;++i) {
            const float x=0.25f*std::sin(2.0*3.14159265358979323846*40.0*i/44100.0);
            const float side=doubler.process(x);
            if(i>22050) { inputPower+=static_cast<double>(x)*x; sidePower+=static_cast<double>(side)*side; }
        }
        assert(std::sqrt(sidePower/inputPower)<0.08);
    }

    // OFF is a zero-Side decode: both outputs equal the source, without loss.
    for(int i=-1000;i<=1000;++i) {
        const float mid=static_cast<float>(i)*0.001f;
        float left=0.0f,right=0.0f;
        stratt::dsp::decodeMidSide(mid,0.0f,left,right);
        assert(left==mid&&right==mid&&stratt::dsp::monoFoldDown(left,right)==mid);
    }

    std::puts("StrattTrack mono compatibility DSP checks OK");
    return 0;
}
