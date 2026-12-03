# StrattTrack DSP reference

This note records the mathematical models used by the current StrattTrack signal path. It is an engineering reference, not a claim that every stage is a physical circuit simulation. Circuit names describe musical voicings; the implementation is original MIT-licensed DSP.

## Discrete-time foundations

For sample rate \(F_s\), sample period is \(T_s=1/F_s\), and normalized angular frequency is \(\omega=2\pi f/F_s\). Frequencies used to design recursive filters must remain below Nyquist \(F_s/2\); StrattTrack uses a conservative design ceiling of \(0.49F_s\) where specified.

A one-pole smoother with time constant \(\tau\) is

\[
a=e^{-1/(\tau F_s)},\qquad y[n]=a y[n-1]+(1-a)x[n].
\]

For an automation ramp, this is preferable to a block-step change because it avoids discontinuities. Coefficients should be calculated outside the audio callback and state should be reset or safely transitioned when the sample rate changes.

## DC blocking

The input conditioning stage uses a first-order DC blocker:

\[
r=e^{-2\pi f_c/F_s},\qquad y[n]=x[n]-x[n-1]+r y[n-1].
\]

The pole \(r\) sets the low-frequency corner. State is maintained independently for left and right channels. Non-finite input resets the affected state; denormal-sized recursive values are flushed to zero.

## Biquad filters

A normalized second-order section is

\[
y[n]=b_0x[n]+b_1x[n-1]+b_2x[n-2]-a_1y[n-1]-a_2y[n-2].
\]

For an RBJ peaking EQ, with \(A=10^{G/40}\), \(\alpha=\sin(\omega_0)/(2Q)\), and \(c=\cos(\omega_0)\):

\[
\begin{aligned}
b_0&=1+\alpha A,& b_1&=-2c,& b_2&=1-\alpha A,\\
a_0&=1+\alpha/A,& a_1&=-2c,& a_2&=1-\alpha/A.
\end{aligned}
\]

Divide all coefficients by \(a_0\). For octave bandwidth \(B\), the bilinear-transform relation used to derive Q is

\[
\frac{1}{Q}=2\sinh\left(\frac{\ln 2}{2}B\frac{\omega_0}{\sin\omega_0}\right).
\]

The implementation validates the quantized denominator using second-order Jury/Schur conditions before accepting new coefficients. An invalid design must not replace the last known-good section.

## ADAA nonlinear processing

For a memoryless nonlinear transfer \(f(x)\) with antiderivative \(F(x)=\int f(u)\,du\), first-order antiderivative antialiasing evaluates

\[
y[n]=\frac{F(x[n])-F(x[n-1])}{x[n]-x[n-1]}.
\]

When the interval is very small, use the limiting value \(f((x[n]+x[n-1])/2)\) to avoid catastrophic cancellation. The transfer and its antiderivative must describe the same curve. For automated drive or circuit selection, integrate the time-varying transfer over the parameter trajectory with bounded quadrature; split intervals at transfer breakpoints (including zero crossings) when that improves accuracy. Bound the refinement depth to keep worst-case CPU predictable on ARM.

For a rational soft-saturation family, the odd component may take the form

\[
g(x)=\frac{x}{1+k|x|},\qquad
G(x)=\frac{|x|}{k}-\frac{\ln(1+k|x|)}{k^2}
\]

for \(k>0\), with the continuous limit \(G(x)=x^2/2\) at \(k=0\). An asymmetric component proportional to \(g(x)^2\) requires its own analytically matched primitive.

## Stereo matrix and width

Mid/Side encoding and decoding are

\[
M=\frac{L+R}{2},\quad S=\frac{L-R}{2},\qquad
L=M+S,\quad R=M-S.
\]

A width control scales Side: \(S'=wS\). Mono fold-down is \((L'+R')/2=M\), so the linear M/S width operation preserves the centre signal. Expansion can nevertheless increase channel peaks and alter inter-channel covariance; bound expansion using measured signal power/covariance rather than assuming every band can independently consume the full stereo safety margin.

Accumulate matrix products in double precision and sanitize at the float audio-bus boundary. Exact dry and wet endpoints should bypass arithmetic to preserve transparent identity.

## Stereo-linked RMS gate detector

For stereo-linked detection, form power from the louder channel:

\[
p[n]=\max(L[n]^2,R[n]^2),\qquad
e[n]=a e[n-1]+(1-a)p[n],
\]

where \(a=e^{-1/(\tau F_s)}\). Compare against squared amplitude threshold \(T^2\), not the raw amplitude threshold. A 3 dB amplitude hysteresis corresponds to a 6 dB power ratio:

\[
T_{close}^2=T_{open}^2 10^{-6/10}.
\]

Keep detector attack/release independent from the audible gate envelope. Bound inputs before squaring and use identical linked gain on both channels to avoid image movement.

## Stereo-linked compressor Peak / RMS detection

StrattTrack exposes a Peak/RMS detector selector. Peak is the default and preserves the previous compressor response. Both detectors are maintained in parallel so mode automation does not reset envelope memory.

For each stereo frame, sanitize and bound the channel magnitudes before power calculation:

\[
p_{max}[n]=\max(|L[n]|^2,|R[n]|^2).
\]

The peak envelope remains amplitude-domain:

\[
e_P[n]=a[n]e_P[n-1]+(1-a[n])\max(|L[n]|,|R[n]|).
\]

The RMS envelope is power-domain:

\[
e_{RMS}[n]=a[n]e_{RMS}[n-1]+(1-a[n])p_{max}[n],\qquad
d_{RMS}[n]=\sqrt{\max(e_{RMS}[n],0)}.
\]

The attack/release coefficient is \(a=e^{-1/(\tau F_s)}\), selecting attack when instantaneous level/power exceeds its current envelope and release otherwise. The selected detector level is divided by the existing linear threshold before entering the unchanged soft-knee ratio computer. Using maximum-channel power (rather than averaging L/R) keeps the threshold calibration stable for hard-panned sources. RMS mode is a true RMS threshold: a sine's steady RMS is 3.0103 dB below its peak, so switching modes intentionally changes compression amount; users can compensate with the existing threshold control.

The selector is appended after all existing parameter IDs. Existing sessions and built-in Clean preset retain Peak mode by default, and the MPC Sample 3+3 Q-Link assignment is unchanged.

## Realtime and numerical invariants

- No heap allocation, mutex/condition-variable wait, file/network I/O, logging, or unbounded loops in the audio callback.
- Do not call expensive transcendental functions per sample where a coefficient, lookup table, or bounded approximation can be prepared ahead of time.
- Sanitize NaN/Inf before they enter recursive state; flush denormals in long-lived filter/envelope memories.
- Keep parameter IDs and existing parameter order stable. Append controls only; update MPC Sample's six Knob FX indices only when the corresponding appended parameter is intentionally selected.
- Verify at 44.1, 48, 96 and 192 kHz where supported, with variable block sizes, in-place buffers, mono/stereo routing, automation ramps, silence/tails, NaN/Inf injection, bypass identity and state reload.
- A host-simulator pass and ARM32/ARM64 cross-build are required before calling a release candidate complete. Hardware listening remains a separate validation step.

## Reference boundary

The equations above are standard discrete-time DSP relationships and the models documented by StrattTrack's current source. Airwindows and Open-MPC are useful comparative references, not permission to copy implementation code. Any borrowed implementation must be checked for its exact licence and attributed in the plugin README; StrattTrack's own DSP remains MIT-licensed.
