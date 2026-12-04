# StrattTrack Imager — research and DSP equations

Research baseline for StrattTrack 1.9.46. This is a behavioural comparison, not a claim to clone proprietary hardware or plug-ins. No third-party DSP source, coefficients, presets or binary assets are imported.

## Stereo mathematics

For a stereo input:

\[
M[n]=\frac{L[n]+R[n]}{2},\qquad S[n]=\frac{L[n]-R[n]}{2}
\]

Decode after processing:

\[
L'[n]=M'[n]+g_S[n]S'[n],\qquad
R'[n]=M'[n]-g_S[n]S'[n]
\]

The mono fold-down is:

\[
\frac{L'[n]+R'[n]}{2}=M'[n]
\]

Thus Side-only widening does not change the immediate Mid/mono signal. This is not a guarantee that later independent nonlinear L/R processing preserves the exact same waveform; StrattTrack's downstream mono-safety stages address that separate boundary.

### Width and covariance ceiling

Let \(P_M=E[M^2]\), \(P_S=E[S^2]\). For a real Side gain \(g\):

\[
E[L'R']=P_M-g^2P_S
\]

The maximum gain that does not create negative L/R covariance is:

\[
g_{max}=\sqrt{\frac{P_M}{P_S}},\quad P_S>0
\]

This is a ceiling, not a target: never force a source wider. Invalid detector values fail closed; a quiet window is neutral. The original full-band covariance guard remains in place for the global Width control.

### Joint multiband safety

Independent Low/Mid/High width gains can each appear safe against the same full-band covariance estimate, while their recombined Side energy exceeds the mono-safe limit. The current Imager therefore estimates three powers from the actual signal:

- P_M: Mid after Center gain;
- P_S0: neutral-width Side baseline after the existing upstream safety and Depth;
- P_S1: recombined Low/Mid/High Side after their individual width gains and Depth.

The allowed Side power is:

\[
P_{allow}=\max(P_M,P_{S0})
\]

The joint correction is:

\[
g_{joint}=\min\left(1,\sqrt{\frac{P_{allow}}{P_{S1}}}\right)
\]

when P_S1 > P_allow; otherwise it is unity. This allows normal correlated content to expand up to the Mid-power boundary, while content that is already Side-dominant is not made less mono-compatible than its neutral-width baseline. The guard is applied once to the recombined Side, not independently to each band.

Power estimates use a one-pole exponential average:

\[
P[n]=P[n-1]+\alpha(x^2[n]-P[n-1]),\quad
\alpha=1-e^{-1/(\tau F_s)}
\]

The Imager power detector uses \(\tau=50\,ms\). The safety gain is smoothed asymmetrically (5 ms engage / 100 ms release) to avoid zippering and rapid width pumping. The target is refreshed at the existing 64-frame control cadence; no parameter, meter, latency or host mapping is added.

### Complementary Side split

With the existing low-pass sections:

\[
S_L=LP_{250}(S),\quad S_R=S-S_L
\]
\[
S_M=LP_{2500}(S_R),\quad S_H=S_R-S_M
\]
\[
S_L+S_M+S_H=S
\]

The residual construction guarantees unity reconstruction when all three gains are 1, even though the practical IIR bands are not mathematically orthogonal. This is why the safety estimator measures the recombined signal rather than assuming independent band powers can simply be added.

### Rotation

The current stereo rotation is an orthogonal L/R transform:

\[
\begin{bmatrix}L'\\R'\end{bmatrix}=
\begin{bmatrix}\cos\theta&-\sin\theta\\
\sin\theta&\cos\theta\end{bmatrix}
\begin{bmatrix}L\\R\end{bmatrix}
\]

It preserves total two-channel energy in exact arithmetic. It is not equivalent to independent channel panning or asymmetry.

## Product and hardware comparisons

| Reference | Published design | Transferable lesson | StrattTrack decision |
|---|---|---|---|
| Waves S1 Stereo Imager | Width, asymmetry, rotation and a separate low-frequency Shuffler; its manual distinguishes image rotation from level balance | Keep rotation orthogonal and separate from pan/balance; treat low-frequency widening as its own choice | Rotation remains orthogonal; Bass Mono and three-band Width are separate controls |
| iZotope Ozone Imager | Width control plus Stereoize for mono/narrow sources; current free product includes visual vectorscopes | A mono-to-stereo effect should create an antisymmetric Side component; visual analysis is optional, not part of the audio algorithm | Retain Stereo Doubler as optional, Side-only generation; no Imager meter or vectorscope |
| Leapwing StageOne 2 | Three-band low/mid/high imaging, Width, Depth, Mono Spread and Phase Recovery | Separate width from depth and avoid blindly amplifying phase-inconsistent content | Three independent bands and Depth retained; global recombined Side safety added; no proprietary phase recovery copied |
| NUGEN Stereoizer 3 | IID and ITD-based psychoacoustic widening with frequency bounds; manual describes mono-compatible operation | Perceptual widening can use level/time differences, but must be evaluated for mono fold-down and transient integrity | No IID/ITD emulation introduced; current decorrelator remains restrained and deterministic |
| SPL Stereo Vitalizer MK2 hardware | Stereo Expander detects off-centre content and feeds an inverted contribution into the opposite channel | Hardware width circuits often alter cross-channel phase relationships; mono fold-down and side-energy behaviour must be checked | Use the principle only as a comparison; no circuit clone or undocumented analogue model |


## Stage placement

Stereo Doubler is the first operation inside the Imager, before Rotation. Its generated Side is therefore included in the subsequent Rotation, Bass Mono, Correlation, Mono Compatibility and Width processing rather than being injected downstream of the protection detectors. The Imager UI places the switch first as well; with `qlinkGroups: rows`, it occupies the first control of the first Q-Link row. Host parameter identity and serialized parameter order remain unchanged.

## DSP references and compatibility

- framework/mpc_plugin.h and docs/host-contract.md: effect bus is two inputs / two outputs; processing is in-place; blocks vary; parameters can change concurrently; audio callback must not allocate, lock, log or perform I/O.
- docs/dsp-cookbook.md: bounded CPU, parameter snapshotting and smoothing; slow ARM32 target governs DSP budget.
- plugins/StrattTrack/src/mono_compatibility.h: finite-safe M/S and covariance primitives.
- plugins/StrattTrack/src/StrattTrack.cpp: production signal flow and 64-frame coefficient/control cadence.
- plugins/StrattTrack/DSP-ROADMAP-2026.md: retain deterministic minimum-phase filters, ADAA and measured CPU gates; do not add oversampling or learned models without device benchmarks.
- Open-MPC documents the supported MPC OS plugin installation/build workflow and host validation context; it does not change the SDK's two-channel effect contract.

Airwindows Console7 is already used elsewhere in StrattTrack as a clean-room adaptation under its MIT licence. It is not an Imager reference implementation. The products above are comparison references only; no proprietary code or coefficients are copied.

## External references

- Waves S1 product: https://www.waves.com/plugins/s1-stereo-imager
- Waves S1 manual: https://assets.wavescdn.com/pdf/plugins/s1-stereo-imager.pdf
- iZotope Ozone Imager: https://www.izotope.com/products/ozone-imager
- Leapwing StageOne 2: https://www.leapwingaudio.com/product/stageone2/
- NUGEN Stereoizer 3: https://nugenaudio.com/stereoizer/
- NUGEN Stereoizer 3 manual: https://nugenaudio.com/files/manuals/Stereoizer3%20Manual.pdf
- SPL Stereo Vitalizer MK2 manual: https://spl.audio/wp-content/uploads/stereo_vitalizer_mk2_9526_manual.pdf
- Open-MPC catalog/build workflow: https://open-mpc.github.io/
