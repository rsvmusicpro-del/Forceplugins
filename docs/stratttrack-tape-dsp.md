# StrattTrack Tape — DSP design notes

## Reference machines and tonal families

These are useful reference points for a warm, rounded response with level-dependent saturation. They are not interchangeable: speed, track width, tape stock, bias, calibration and record/repro EQ materially change the result.

- **Ampex ATR-102** — two-track mastering reference; a classic mix-bus / print-machine character. The transport is known for stable tape handling and low flutter.
- **Studer A800** — 2-inch multitrack reference; strong low end, presence and cohesive saturation. Tape stock, calibration, speed and bias are central parts of its sound.
- **Studer A80 / A820** — high-end professional machines, with the A820 commonly treated as a top-tier mastering/transfer deck.
- **Studer J37** — tube-era multitrack reference with a distinct older recording-chain character.
- **Otari MTR-90** — professional 16/24-track workhorse; useful reference for a clean, solid multitrack response.
- **Telefunken M15A** — professional broadcast/studio deck and a useful European machine reference.
- **Nagra IV-S / T-Audio** — precision portable / professional mastering references; generally valued for stability and fidelity rather than exaggerated coloration.
- **Revox B77 / PR99** — consumer and prosumer machines; useful for a softer, less high-headroom reel-to-reel character.
- **Ampex 440 / AG-440** — classic multitrack electronics and tape coloration reference.
- **Sony APR-5000 series** — professional mastering / broadcast reference.

Primary reference material: Universal Audio's Studer A800 and Ampex ATR-102 manuals, the Canadian Conservation Institute's reel-to-reel recorder survey, and Otari's MTR-90 specifications.

## Physical principles to retain

1. **Magnetic hysteresis and saturation.** The recorded flux is not a linear function of record field. As the medium approaches its saturation magnetisation, incremental output falls and the transfer generates harmonics. This is the source of level-dependent soft compression and much of the characteristic distortion.
2. **Bias.** An ultrasonic bias signal linearises small-signal magnetisation and changes sensitivity/distortion. Under- and over-bias alter the HF response and saturation character.
3. **Record/playback equalisation.** NAB and IEC/CCIR time constants apply pre-emphasis and complementary de-emphasis. The playback curve depends on tape speed and machine calibration.
4. **Head bump.** The magnetic head/tape geometry creates a low-frequency response rise. Its frequency and magnitude depend on tape speed, head geometry and track width.
5. **Playback losses.** Spacing, finite head gap and tape thickness reduce high-frequency output. With spatial wavenumber (k=2\pi f/v), representative loss terms are:
   [
   G_s=e^{-kd},\qquad
   G_g=\frac{\sin(kg/2)}{kg/2},\qquad
   G_t=\frac{1-e^{-k\delta}}{k\delta}
   ]
   where (d) is head-to-tape spacing, (g) is head gap, (\delta) is tape thickness and (v) is tape speed.
6. **Transport modulation.** Wow and flutter are low- and high-rate speed variations. They are deliberately outside this first low-CPU Tape stage.

## Magnetic hysteresis model (research reference)

A more physical model can use Jiles–Atherton magnetisation. In one common form:
[
M_{an}=M_s\left(\coth(Q)-\frac{1}{Q}\right),\qquad
Q=\frac{H+\alpha M}{a}
]
and
[
\frac{dM}{dH}=
\frac{(1-c)\delta_M(M_{an}-M)}
{(1-c)\delta k-\alpha(M_{an}-M)}
+c\frac{dM_{an}}{dH}.
]
This requires careful branch handling, numerical integration and oversampling for stability. The open-source AnalogTapeModel / CHOWTape work is a valuable research reference, but its GPL-3.0-derived implementations must not be copied into this MIT project without a deliberate licence change. The present StrattTrack implementation is a lightweight original approximation, not a claim to solve the full Jiles–Atherton equations.

## Implemented Tape stage

The new single Tape control is appended after all released parameters. Its default is 0%, which is a bit-transparent bypass. The signal order is:

[
\text{Sampler Taste}\rightarrow\text{Tape}\rightarrow\text{Valve}\rightarrow\text{Velvet}
]

Let (a\in[0,1]) be the smoothed Tape amount, (D=1+3a), and (m[n]) be the bounded magnetic-memory state. The odd rational transfer is:
[
T(x)=x\frac{27+x^2}{27+9x^2},\quad |x|\le3
]
with its input clamped to ([-3,3]). It has unity small-signal slope and a zero-slope tangent at the endpoints (\pm3), avoiding a per-sample transcendental function.

The driven magnetic input and level-normalised output are:
[
u[n]=\operatorname{clip}(D x[n]+0.10a\,m[n-1],-3,3),\qquad
s[n]=\frac{T(u[n])}{D}.
]
The memory follows a one-pole state:
[
m[n]=m[n-1]+\alpha_m(s[n]-m[n-1]),\quad
\alpha_m=1-e^{-1/(F_s\tau_m)},\quad \tau_m=2.5\text{ ms}.
]
This is a low-cost hysteresis-like memory term, not a full physical hysteresis solver.

The playback/head shading uses two further one-pole states:
[
h[n]=h[n-1]+\alpha_h(s[n]-h[n-1]),\quad
\alpha_h=1-e^{-2\pi(15500)/F_s}
]
[
b[n]=b[n-1]+\alpha_b(x[n]-b[n-1]),\quad
\alpha_b=1-e^{-2\pi(110)/F_s}
]
and the output is:
[
y[n]=h[n]+0.025a\,b[n].
]
The coefficients are calculated in `prepare()`; the audio callback performs only bounded arithmetic and one-pole updates. The user-facing amount is smoothed in the existing sample loop. There are no allocations, locks, I/O, random generators or per-sample transcendental calls.

## Useful general audio equations

- Decibel amplitude conversion: (A=10^{G_{dB}/20}); power ratio: (P=10^{G_{dB}/10}).
- One-pole smoothing: (y[n]=y[n-1]+\alpha(x[n]-y[n-1])), with (\alpha=1-e^{-1/(F_s\tau)}).
- Biquad transfer: (H(z)=\frac{b_0+b_1z^{-1}+b_2z^{-2}}{1+a_1z^{-1}+a_2z^{-2}}); stable poles must remain inside the unit circle.
- Nyquist limit: (f< F_s/2); practical coefficient design uses a margin below Nyquist.
- RMS: (x_{RMS}=\sqrt{\frac1N\sum_{n=0}^{N-1}x[n]^2}).
- Peak level: (L_{dBFS}=20\log_{10}(\max_n|x[n]|)).
- Stereo Mid/Side: (M=(L+R)/2,\ S=(L-R)/2); decode (L=M+S,\ R=M-S).
- Correlation: (\rho=\frac{E[LR]}{\sqrt{E[L^2]E[R^2]}}), with finite floors in the denominator.
- First-order ADAA for a static nonlinearity (f) with antiderivative (F): (y[n]=\frac{F(x[n])-F(x[n-1])}{x[n]-x[n-1]}), using the derivative limit when the interval is very small.

## Known scope and next DSP roadmap

This first release intentionally implements one practical Tape amount knob for the MPC's low-power ARM targets. It does **not** yet model selectable 7.5/15/30 IPS speeds, tape formulations, calibrated bias, NAB/IEC curves, full Jiles–Atherton hysteresis, wow/flutter, hiss/hum or record/repro path selection. These should be separate, measured roadmap items rather than implied by the single Tape knob.

Future order: (1) extend the objective level-matched spectral and THD sweeps at 44.1/48/96/192 kHz; (2) compare 7.5/15/30 IPS EQ and head-bump curves; (3) evaluate an oversampled hysteresis model only if CPU budget allows; (4) add optional transport modulation/noise only behind independent controls and deterministic tests. The new ADAA implementation is an alias-reduction step, not a full tape-machine or physical hysteresis model.
