## StrattTrack 1.9.54 — Drive circuit families, bass protection and sampler voicings

The Drive stage retains the original rational saturator as model 0 (Console) and adds five original circuit-inspired profiles. For profile j, the nonlinear core is b_j(x) = x / (1 + k_j |x|), with k_j = 0.22 d (1 + 5d) c_j, d in [0,1]. The output is F_j(x,d) = r_j x + (1-r_j)b_j(x) + q_j b_j(x)^2, where c_j, r_j and q_j set curvature, internal clean blend and even-harmonic loading. Profile parameters are interpolated continuously, and the antiderivative uses the corresponding weighted primitives. The Mid OD profile adds a stateful 720 Hz high-pass / 5.2 kHz low-pass contour around its nonlinear stage; its contribution follows the smoothed model selector and its filter state is reset when inactive. The ADAA integrator follows the simultaneous input, Drive and model trajectory with the existing bounded 8-point Gauss-Legendre method and depth-two refinement. The clean endpoint remains exactly F(x,0)=x. A restrained profile-specific level trim, calibrated against a 0.5-peak sine, partially compensates average level loss without forcing every profile to unity RMS or consuming all available headroom. The compensation is included in the antiderivative, so it does not compromise ADAA. No fixed oversampling or per-sample transcendental calls are introduced.

Drive Bass protection uses a one-pole low-band estimate l[n]=l[n-1]+alpha(x[n]-l[n-1]), with a 140 Hz -3 dB corner. At protection g in [0,1], the saturator receives x_g[n]=x[n]-g l[n] and its output is recombined as y[n]=F(x_g[n],d,m)+g l[n]. Thus g=0 retains full-band Drive and g=1 returns the estimated low band without nonlinear processing. The state is per-channel, denormal-flushed and continuously updated, with no added latency.

Sampler Taste now offers Classic, MPC60-inspired, SP-1200-inspired and S950-inspired reconstruction profiles. Each profile has its own precomputed TPT-SVF coefficient table and quantizer-scale trajectory; coefficient design remains in prepare(), while the sample loop indexes and linearly interpolates adjacent model tables for click-reduced automation. These voicings intentionally reproduce broad tonal tendencies rather than claiming exact hardware sample-rate, converter or filter replication. Classic retains the former default transfer. All profiles preserve the zero-amount bit-transparent bypass, polyphase resampler, IMA ADPCM path, latency alignment and bounded state.

The new controls are appended after all existing parameters: Drive Model, Drive Bass and Sampler Model. Existing parameter IDs/order, built-in program values, preset recall, automation indices, UID and MPC Sample hardware knob mapping are preserved. The six MPC Sample knobs continue to map to Output, HP Freq, LP Freq, Preamp, Drive and Circuit Mix; advanced new controls are exposed on the Colour page of the full MPC UI. The DSP is original MIT-licensed code and is not a port of proprietary plugins or firmware.

## StrattTrack 1.9.53 — RMS gate detector and stereo linking

Gate threshold decisions now use a one-pole estimate of squared signal amplitude instead of a peak envelope. For each sample, the linked detector uses the greater channel energy, p[n] = max(L[n]^2, R[n]^2), with inputs bounded to +/-16 before squaring. Its state follows e[n] = a e[n-1] + (1-a)p[n], where a = exp(-1/(tau Fs)), using 1 ms attack and 5 ms release. This makes the threshold a stable RMS-like energy decision, avoids waveform zero-crossing chatter, and preserves sensitivity for hard-panned material. Open threshold is T^2; the 3 dB amplitude hysteresis close threshold is T^2 * 10^(-6/10). The audible gain envelope still uses the user's Attack/Release controls and Hold, with the same 60 dB default range. A regression checks RMS calibration against a sine whose peak crosses the threshold but whose RMS does not. No Gate parameter IDs or order change.

## StrattTrack 1.9.52 — denormal-safe Tape colour state

The Tape stage now flushes sub-`1e-30` values after each recursive update in its magnetic-memory, playback-head low-pass and head-bump low-pass states, and at its output boundary. This prevents a quiet or near-silent programme tail from leaving subnormal values in three continuously active colour paths, particularly on ARM64 where the SDK's denormal scope is the final fallback rather than a reason to leave DSP state unbounded. The transfer and coefficient equations are unchanged: `d = 1 + 3a`, `S(x) = x(27 + x²)/(27 + 9x²)`, `m[n] = m[n−1] + αm(S(x[n]) − m[n−1])`, and `z[n] = z[n−1] + α(x[n] − z[n−1])`. A regression feeds a subnormal sample and verifies exact zero output plus clean subsequent state against a fresh instance. No parameters, stage order, presets, Q-Link mappings, latency or normal-level response change.

## CPU optimization — exact neutral filter bypass

Biquad bell, shelf and resonant-boost design now short-circuits exact zero-dB requests to the existing identity-section path. Graphic-EQ Q calculation is skipped for exact neutral bands. The identity setter clears recurrence state exactly as the previous coefficient path did. No approximation, transfer-function change, parameter/state mapping change, or sample-loop change is introduced.

## ADAA spectral validation — physical-frequency sweep

The offline ADAA comparison now supplements its normalized-frequency matrix with a coherent physical-frequency sweep: two-tone intermodulation near 7.6/10.7 kHz is checked at 44.1, 48, 88.2, 96 and 192 kHz against the 8x band-limited reference. The test selects FFT bins per rate, preserving coherent analysis while checking sample-rate scaling. This is a validation-only change: it does not alter the production transfer, plugin parameters, latency or CPU cost.

## StrattTrack 1.9.42 — zero-cost adaptive Clarity bypass

When Clarity is at its exact neutral setting, the adaptive 3.2 kHz detector and its two band-pass filters now stop processing and clear their recursive/envelope state. This removes needless per-sample detector work while the feature is bypassed and ensures re-engagement begins without stale gain reduction. The audio samples remain exactly unchanged at 0% Clarity. No parameter IDs/order, presets, Q-Link mappings, latency or active-stage transfer change. A compiled regression checks exact bypass, detector reset and clean re-engagement.

## StrattTrack 1.9.39 - sample-rate-aware graphic EQ

The shared Biquad bell design used by the Graphic EQ now installs exact unity coefficients when its requested centre frequency is at or above 0.49 × Fs. This prevents 8 kHz sessions from folding 8-20 kHz bands into the audible 3.9 kHz region. Below the digital design margin, the original RBJ bell coefficients, Q, gain and Jury stability validation remain unchanged. The unity transition also clears old recursive memories, so a later sample-rate increase cannot leak stale state. The regression checks exact bypass at 16 kHz / 8 kHz Fs, +6 dB at 20 kHz / 44.1 kHz Fs and state-clean re-entry.

## StrattTrack 1.9.38 - sample-rate-aware EQ and colour voicing

The Pultec resonant HF boost, Pultec HF attenuation pole, Warmth high shelf, fixed Valve shade and Velvet shade no longer fold an unavailable high-frequency corner down to 0.45-0.49 Fs. If a selected or nominal corner is at/above 0.49 Fs, the corresponding branch becomes unity/bypass. Below that margin, the original filter transfer is retained. The one-pole alpha helper returns 1.0 for unavailable top-shading corners; with the existing high-shelf equation this is exact unity. Biquad high shelves and resonant boosts install exact unity coefficients. This prevents 8 kHz and other low-rate sessions from moving 10-20 kHz voicing into the audible 3-4 kHz band. No parameter IDs, automation ranges, preset values, signal order, latency or host mappings change. A compiled regression verifies bypass, active 16 kHz boost at 44.1 kHz and clean state re-entry.

## StrattTrack 1.9.37 - near-Nyquist low-pass transparency

The standard second-order Butterworth LP and the optional 1st-6th-order Cleansweep LP now bypass when the requested corner is at or above 0.49 times Fs. The previous 0.45 times Fs clamp silently moved the default 22 kHz LP to 19.845 kHz at 44.1 kHz and 21.6 kHz at 48 kHz, creating unintended top-end attenuation. Requests below 0.49 times Fs retain the original bilinear-transform Butterworth design; HP cutoff handling is unchanged. Entering or leaving bypass clears recursive memories, so stale filter state cannot create a transient when automation crosses the limit. The bypass path is zero-latency, allocation-free and transparent for finite samples. Regression coverage verifies exact bypass at 44.1 kHz and the -3 dB response at a representable 22 kHz / 48 kHz corner, for Cleansweep orders 1-6.

## StrattTrack 1.9.36 — Input DC conditioning

The Input page's raw stereo inputs now pass through independent 2 Hz first-order DC blockers before Preamp, Phase L/R and Console7. The coefficient is prepared outside the audio callback, state uses double precision, invalid samples reset only the affected channel's blocker, and recursive memories flush below 1e-30. At 20 Hz the magnitude loss remains below 0.1 dB; steady DC offset decays to numerical silence. This removes converter/interface DC before the +18 dB Preamp and Console7's nonlinear gain-cubed drive. No control, parameter ID, preset, latency or Console7 transfer change is introduced.

## StrattTrack 1.9.35 — near-mono covariance-safe Width expansion

The previous `sidePower <= minimumPower` early return was too broad: a nonzero Side component below the activity floor could still be multiplied by the requested Width and exceed Mid power, making a positive L/R covariance negative. The guard now bypasses the covariance ceiling only for mathematically exact zero Side power. Any nonzero Side power proceeds through the double-precision ceiling, while the existing two-channel quiet-window bypass remains unchanged. This preserves exact mono transparency and prevents covariance reversal for near-mono low-level material.

## StrattTrack 1.9.34 — one-sided covariance-safe Width expansion

The Width covariance guard no longer treats a single near-silent channel as a globally quiet detector window. With one active channel, the M/S expansion can generate an anti-correlated pair even when input covariance is zero; the previous early return could permit this at 200% Width. The guard now retains the neutral bypass only when both channel powers are below the activity floor and otherwise computes the ceiling from broadband Mid/Side powers in double precision. A regression covers exact and near-silent left channels against an active right channel. Genuine stereo silence, narrowing, 100% Width, parameter identities, presets and latency are unchanged.

## StrattTrack 1.9.33 — full-band covariance guard for Width

The Width ceiling now uses a dedicated 50 ms covariance estimator on the complete post-Bass-Mono L/R signal, matching the spectrum to which the Width control is applied. The separate high-passed correlation detector remains unchanged and continues to ignore low-frequency anti-phase content when making the musical Correlation/Auto decisions. This closes a cross-band gap: a high-passed estimate could see correlated upper content while residual low-frequency Side still made the complete signal anti-correlated. Expansion is held at unity until valid broadband detector energy is available; narrowing and 100% Width remain immediate. The detector adds three scalar states and one bounded EMA update per sample, no new parameters, no allocation, no per-sample transcendental calls, no latency, and no change to presets, saved-state IDs or Q-Link mappings. A deterministic 48 kHz regression combines 80 Hz anti-phase Side with 1 kHz in-phase Mid and proves that the old high-band-only ceiling would allow expansion that worsens an already negative full-band covariance, while the new ceiling caps expansion at unity.

## StrattTrack 1.9.29 — Velvet coloration stage

For amount `a` in [0, 1], Velvet uses the existing independently tested `CircuitAdaa` rational transfer with a deliberately low drive ceiling `d = 0.28a`: `k = 0.22d(1 + 5d)`, `base = x / (1 + k|x|)`, `F(x,d) = base + 0.055d·base²`. Its analytic antiderivative integrates both the odd saturation branch and the even-harmonic term, avoiding the foldback of a memoryless waveshaper. A 3 Hz DC servo removes the asymmetry's offset; a one-pole 13.5 kHz low-pass rounds the top, and a 48% × amount parallel blend keeps the effect deliberately restrained. The control is smoothed at the existing 64-frame cadence, its ADAA/filter/DC histories are independent from Drive and reset safely, and amount 0 returns the original sample exactly. No oversampling, allocation, locks, I/O, or per-sample transcendental calls are added. This is an original Airwindows-inspired colour treatment, not a port or bit-exact emulation.

## StrattTrack 1.9.28 — Coloration coefficient caching

Warmth and Clarity use the same RBJ low/high shelves and bell sections on the clean and driven parallel paths. Their coefficient design is now cached against the smoothed control values. Coefficients are regenerated only when Warmth or Clarity changes, and both channels/paths are updated as one control-rate operation; recursive delay memories are never copied or reset by the cache. Reset/prepare invalidates the cache so the first process block always designs coefficients for the current sample rate and restored parameter state. The transfer functions, smoothing law, frequency/Q/gain values, parallel blend, filter histories, CPU real-time constraints and host parameter contract are unchanged. This specifically removes repeated sin/cos/sqrt/pow work from steady-state coloration without altering rendered samples.

## StrattTrack 1.9.27 — Pultec low-frequency interaction calibration

The fitted EQP-1A low-frequency interaction contour is centred at 10 × the selected 20/30/60/100 CPS frequency, following Pulse Techniques' published description of the lift-and-dip feature approximately one decade above the selected low shelf. The independent boost and attenuation shelves keep their √2 corner-frequency offset. Their control laws, maximum depth, HF boost Q/gain relationship, HF attenuation shelf, per-channel state, 64-frame coefficient cadence and signal-chain placement are unchanged. The updated numerical contract checks the low-shelf split, decade-centred contour, HF resonant peak and high-shelf endpoints. This is a curve-informed digital approximation; it does not claim component-level or bit-exact UAD emulation.

## StrattTrack 1.9.26 — covariance-bounded stereo width

The Width control retains its Mid/Side matrix, so the mono fold-down reference (Mid) remains unchanged. For expansion above 100%, a block-rate ceiling is derived from the measured high-passed L/R covariance: widening cannot create negative output cross-covariance from a non-negative starting point; already negative covariance is not made worse because expansion is capped to unity. Positively correlated material can still widen up to the covariance limit; neutral or anti-correlated material is not pushed further toward phase opposition. Narrowing and 100% width remain unchanged. The correlation detector continues updating sample-by-sample; only the square-root ceiling is evaluated once per 64-frame chunk. No parameter IDs/order, defaults, presets, Q-Link mappings, latency or saved-state layout change. Compiled regressions cover positive, zero and negative correlation, unequal channel powers, quiet/invalid detector windows and the covariance inequality.

## StrattTrack 1.9.25 — asymmetric Drive harmonics

Drive/Circuit now adds a restrained, Drive-scaled even-harmonic component to its existing rational soft-saturation curve. The asymmetry is zero at Drive=0 and rises smoothly to 5.5% at full Drive, adding a subtle second-harmonic character without changing the existing control layout, parameter IDs, automation range, presets, or signal order. The ADAA antiderivative now includes the exact integral of the squared saturation branch; a cancellation-safe small-signal series and the existing adaptive input/Drive trajectory integration keep the new component antialiased under fast automation. The downstream 3 Hz DC servo removes the asymmetric transfer's DC component. Independent numerical tests compare the transfer and integrated output against high-resolution Simpson references.

## StrattTrack 1.9.24 — finite-safe host output boundary

A final finite-value guard now protects every host output channel, including mono fold-down, after the master gain. Finite programme samples pass through unchanged; NaN and positive/negative infinity are replaced with silence rather than being sent to the MPC host. This is a last-resort bus boundary and does not alter normal gain staging or the internal DSP signal flow. Regression tests cover finite values and all non-finite float classes.

## StrattTrack 1.9.23 — finite-safe M/S sample boundary

The shared M/S matrix now contains non-finite channel samples locally (invalid samples become silence), treats a non-finite Side gain as transparent unity, and bounds the Side gain to the Imager's supported 0–200% range. Double-precision matrix arithmetic remains in place and the final float conversion is bounded to the representable float range. Valid in-range programme material is unchanged. Regression coverage includes NaN/Inf in either channel, invalid gain, and the maximum supported Width.

## StrattTrack 1.9.21 — correlation power-domain guard

Normalized correlation is defined only for non-negative mean-square powers and a non-negative activity floor. The shared helper now fails neutral (rho = 0) for negative powers, zero/negative channel powers, or an invalid negative floor before forming the double-precision denominator. The live detector supplies positive EMA powers and a positive 1e-9 floor, so normal programme transfer, the activity threshold, smoothing, Side gain, Mid invariance, CPU path and parameter/state compatibility are unchanged. Independent regression vectors cover negative powers, invalid floors, zero power and the valid zero-floor boundary.

## StrattTrack 1.9.20 — shared normalized correlation

The dedicated 20 ms Mono Compatibility estimator now calls `normalizedCorrelation()` rather than forming `sqrt(powerL * powerR)` in float. The shared helper promotes the product and division to double precision, rejects non-finite and below-floor windows, and clamps rho to [-1, +1]. This removes a duplicate estimator implementation and makes the general Correlation and Auto Mono Compatibility paths numerically consistent. No audible transfer is changed for ordinary bounded programme levels; detector time constants, thresholds, parameter/state identities, presets and latency remain unchanged. Regression vectors include very large finite powers whose float product would overflow, plus asymmetric power normalization.

## StrattTrack 1.9.19 — lower-cost Drive automation integration

The adaptive five-point Gauss–Legendre Drive/Circuit integrator now uses a 1e-7 relative refinement threshold rather than 1e-9. The transfer function, input/Drive interpolation, depth-three recursion cap, zero-crossing split and steady-Drive analytic ADAA are unchanged. Independent Simpson-reference regressions retain the 2e-6 absolute acceptance limit; tested full-range ramps remain below 3e-7 absolute error. This reduces unnecessary subdivisions in converged intervals while retaining the same strict worst-case bound and real-time-safe bounded work.

## StrattTrack 1.9.15 — shared Full Mono gain computation

The Full-mode square-root Side-gain split is calculated once per sample and reused at both the Imager and final post-Out-Pan guard. This halves the repeated square-root work in that mode while preserving the exact gain value, smoothing response, Mid component, output balance, parameters, presets, latency and project-state compatibility.

## StrattTrack 1.9.14 — Full Mono protection after output balance

Out Pan is applied before the final Full-mode Side guard. This closes a mono-compatibility hole: asymmetric output balance can regenerate Side after an earlier M/S collapse. The final guard reuses the existing 5 ms engage / 100 ms recovery gain and detector, preserving the mono Mid component without a new detector, parameter, latency or allocation. Off and Auto modes retain their existing output-balance law.

## StrattTrack 1.9.12 — requested signal-path contract

The eight-page MPC layout and the requested processing order are now stated consistently across the implementation and documentation. The fixed legacy ADAA valve voicing is explicitly owned by Circuit Mix as its final internal substage; this is a structural clarification only, with the same transfer function, per-channel memory, ordering relative to the parallel blend, output level and latency. It is not a separate user-visible processor after Circuit Mix. The full Mono Compatibility mode retains its final strict dual-mono invariant by reusing the Imager's smoothed Side-gain decision; Auto continues to act in the Imager before Width.

## StrattTrack 1.9.7 — bounded Drive automation quadrature

The Drive/Circuit ADAA continues to integrate the same rational transfer along the linearly interpolated input and smoothed Drive trajectory. Adaptive five-point Gauss–Legendre refinement is capped at depth three rather than six: the maximum work falls from 1,275 to 155 transfer evaluations per interval, or 310 for a trajectory split at an input zero crossing. This is a deterministic upper bound suitable for the real-time audio callback. The compiled regression retains independent high-resolution Simpson comparisons for the eight representative ramps and the deterministic full-range sweep; no tested case exceeds the 2e-6 absolute error limit. Steady-Drive analytic ADAA, gain law, parameter/state contract and latency are unchanged.

## StrattTrack 1.9.6 — eight-page UI and explicit DSP ordering

The MPC UI exposes eight functional pages — Input, Imager, Filters, Pultec EQ, Graphic EQ, Dynamics, Colour and Output. The Input page presents Preamp; Phase L/R; Invert L-R; Pan L/R; Console Fader. Imager controls follow the DSP order: Rotation; Bass Mono; Correlation; Mono Compatibility / Mono Threshold; Width; Stereo Doubler; Low/Mid/High Width; Center; Depth. The overall DSP order is: Preamp; Phase L/R; Invert L-R; dual input Pan L/R matrix; Console7 (Console Fader); Rotation; Bass Mono; Correlation; Mono Compatibility / Mono Threshold; Width / Stereo Doubler; multiband Width; Center / Depth; HP/LP; Cleansweep; Pultec EQ; Graphic EQ; Gate; Compressor; Drive; Warmth; Clarity; Circuit Mix; Out Pan; Output. The fixed, low-level ADAA valve voicing remains Circuit Mix's final internal substage. Mono Compatibility Auto acts in the Imager before width shaping; Full mode reuses the same smoothed Side-gain decision as a final strict dual-mono invariant. The obsolete four-band EQ, its ten parameters, and the unused input and compressor-mix parameter slots are removed. All useful user controls are host-automatable; Comp GR is read-only telemetry.

## StrattTrack 1.9.5 — frequency-aware mono-compatible width

The INPUT-page Correlation detector now measures normalized L/R correlation above the smoothed Bass Mono crossover. This prevents anti-phase sub/bass energy from unnecessarily reducing the width of healthy upper-frequency stereo content. The Bass Mono Side high-pass continues to attenuate low-frequency Side independently; the correlation safeguard then acts on the full Side path using the upper-band correlation decision. The normalized estimator rejects non-finite and below-floor energy, uses double precision for its denominator, and clamps rho to [-1, 1]. The existing smooth knee and 8/120 ms Side-gain smoothing are unchanged. Mid remains untouched by Side processing, so mono fold-down level is preserved. No parameter, preset, Q-Link, latency, allocation or project-state change is introduced.

## StrattTrack 1.9.4 — musical negative-correlation Side control

The INPUT-page Correlation control now has a smooth soft knee: it is transparent for rho >= -0.15 and progressively attenuates only the Side component as correlation approaches -0.90. A smoothstep curve gives zero slope at the knee boundaries, avoiding an abrupt width change; the selected 0–100% control sets the maximum reduction depth. Its Side-gain target engages over 8 ms and recovers over 120 ms, preventing flutter when programme material crosses the knee. Mid is preserved exactly by the M/S reconstruction, so mono fold-down level is unchanged. The separate final Mono Compatibility Auto/Full safeguard retains its independent 20 ms detector and 5/100 ms asymmetric smoothing. No parameter, preset, Q-Link, latency, allocation or project-state change is introduced.

## StrattTrack 1.9.3 — exact-unity biquad bypass for ARM CPU headroom

The channel-strip RBJ biquad now recognizes an exact unity transfer after its double-to-float coefficient boundary: b0 is exactly 1 and the quantized numerator feedback coefficients equal the denominator feedback coefficients. On that exact condition it clears recursive memory, marks the section inactive and bypasses its per-sample recurrence while retaining finite-value and denormal handling. A subsequent non-neutral coefficient design reactivates the recurrence. The optimisation benefits the neutral default state in particular: all sixteen graphic-EQ bands and the four broad Warmth/Clarity sections begin flat, and the Pultec resonant interaction/boost sections can also be neutral. It introduces no approximate threshold, gain change, latency, allocation, parameter or state-format change. The static contract now checks the bypass predicate, state clear, reactivation and finite-safe fast path; the full native/ARM and host-simulator workflow verifies integration.

## StrattTrack 1.9.2 — double-precision final stereo-safety matrix

The final Mono Compatibility stage now promotes L/R to double precision before forming Mid and Side, scales Side in double precision, and converts back to float only at the output boundary. This avoids an unnecessary float rounding step in the last stereo matrix, where nearly identical or opposite channels can expose cancellation error. The mode transfer, 20 ms correlation estimator, 5 ms engagement, 100 ms recovery, stage order, output balance and mono fold-down contract are unchanged. The standalone helper regression now checks the matrix against an independent double-precision reference across near-adjacent float samples and 41 signal exponents. No parameters, state layout, latency, allocation or per-sample transcendental work are added.

## StrattTrack 1.9.0 — faster final mono-compatibility response

The final Mono Compatibility safeguard now maintains a dedicated 20 ms normalized L/R correlation estimator; the general Correlation width safeguard remains at 50 ms. This shortens detection of a newly anti-correlated stereo image while keeping the existing independent 5 ms Side-gain engagement and 100 ms recovery smoothing. The estimate is taken after the permanent valve stage, so the protection evaluates the signal that reaches output balance. Mid and the mono fold-down remain invariant. No parameter IDs/order, presets, Q-Link mappings, latency, allocation or project-state changes are introduced. The dedicated time constant is checked by the static DSP contract and the complete host validation workflow.



## StrattTrack 1.8.9 — asymmetric mono-protection recovery

Mono Compatibility Auto now uses asymmetric Side-gain smoothing: protection engages with a 5 ms time constant, while stereo width recovers over 100 ms. The correlation estimator and threshold transfer remain unchanged. This responds quickly to sustained anti-correlated material but avoids rapid width pumping when the 50 ms correlation estimate moves around the threshold. Mid and the mono fold-down remain invariant; Off and Full retain their previous target behavior. The two coefficients are calculated once per host callback, with no added per-sample transcendental work, parameters, latency, allocation or project-state changes. A compiled helper regression checks fast engagement, slow recovery and eventual convergence.

## Design references

The combined gate/compressor workflow takes conceptual inspiration from Airwindows **Dynamics**, which describes source-triggered gating with compression applied to the gated programme, and the parallel/New-York blending approach commonly used with compressors. The Airwindows **Gate** description also explores a negative-saturation transition toward silence; StrattTrack deliberately retains its clean gain-envelope gate rather than importing that nonlinear coloration. The Open-MPC Airwindows Collection is a useful reference for how these dynamics tools are exposed on MPC hardware. No Airwindows DSP source code is copied into these new dynamics stages; the implementation is original and follows this repository's linked-stereo, zero-latency, no-allocation audio-thread constraints.

References:
- Airwindows Dynamics: https://www.airwindows.com/dynamics/
- Airwindows Gate: https://www.airwindows.com/gate/
- Airwindows source repository (MIT): https://github.com/airwindows/airwindows
- Open-MPC Airwindows Collection: https://open-mpc.github.io/p/c/airwindows-collection.html

## StrattTrack 1.8.5 — gate hold and parallel compressor blend

Gate Hold adds a sample-count hold stage after the independent 1 ms attack / 10 ms release detector and 3 dB hysteresis. Once the detector has opened the gate, brief level dips below the closing threshold no longer trigger immediate attenuation: the gate waits for the selected 0–250 ms hold interval before applying the existing Gate Release envelope. The default is 40 ms. The timer is bounded by the validated sample rate, uses integer state only in the audio loop, and adds no allocation, lock or per-sample transcendental work.

Comp Mix adds a smoothed 0–100% parallel blend between the gate-processed dry signal and the compressor-plus-makeup signal. At 100% the previous fully compressed signal is preserved; at 0% the compressor is inaudible while the gate remains active; intermediate values provide New-York-style parallel compression. The compressor detector still listens to the pre-gate source, stereo linking is unchanged, and the Comp GR meter continues to report compressor reduction independently of gate attenuation, makeup and parallel mix. Both parameters are appended after all existing controls, preserving all historic parameter IDs/order, project state, presets, UID S4X3 and MPC Sample knob mappings.

## StrattTrack 1.8.4 — compressor soft knee and gate envelope

The compressor transfer now uses a fixed 6 dB soft knee in the level domain. Its gain curve is precomputed into the existing 1025-point quartic-grid LUT whenever the smoothed ratio changes, so the real-time sample loop remains free of logarithms, exponentials and allocation. Below the lower knee boundary the gain is exactly unity; above the upper boundary the selected ratio is exact. The 1:1 setting remains transparent. Stereo linking, detector attack/release, makeup gain and the existing gain-reduction telemetry remain unchanged.

The gate now separates threshold tracking from the audible gain envelope. A fast 1 ms attack / 10 ms release detector feeds the existing 3 dB hysteresis, while the actual gain opens with the Gate Attack coefficient and closes with Gate Release. Gate Hold now supplies the short transient-gap protection; the audible opening/closing time constants remain user-controlled. The 6 dB knee width remains fixed.

## StrattTrack 1.8.3 — graphic EQ upper-band centre accuracy

The 20 kHz graphic-EQ band was previously marked available through 0.49 × sample rate but its shared peaking-biquad and Q design clamped the centre to 0.45 × sample rate. At 44.1 kHz this left the control enabled while moving its centre from 20 kHz to 19.845 kHz. The graphic-EQ bandwidth, Q and peaking-biquad design now use the same 0.49 × sample-rate boundary as the availability test. The bandwidth remains explicitly limited by the distance to Nyquist, and the stored float denominator still passes the second-order Jury/Schur stability checks before coefficients are accepted. A regression independently verifies the exact 20 kHz centre and +12 dB peak at 44.1 kHz. No parameter identity, order, range, preset, latency or real-time processing contract changes.

## StrattTrack 1.8.2 — precision-matched Pultec shelf corners

The Pultec low-boost, low-attenuation and high-attenuation first-order split
filters now derive their smoothing coefficient from the exact digital -3 dB
corner of the one-pole transfer function. For
y[n] = a x[n] + (1-a)y[n-1], with d = 1-cos(2πf/Fs), the coefficient
is a = sqrt(d² + 2d) - d. This replaces 1-exp(-2πf/Fs), whose
analogue-frequency approximation shifts the corner upward at high frequencies:
the nominal 10 kHz high-attenuation setting previously landed near 12.43 kHz
at 44.1 kHz sample rate. The cutoff is bounded to 0.45 × sample rate before
coefficient design. The same exact mapping is used for the 20/30/60/100 Hz
low boost and the 1.414× low-attenuation turnover, retaining their intended
relationship. The regression independently checks the -3 dB magnitude at
every selectable frequency over 8–384 kHz. No parameter identity, control
range, topology, latency, or audio-thread behaviour changes.

## StrattTrack 1.8.1 — warm valve voicing

The permanent hybrid triode stage keeps its existing transfer topology, analytic
antiderivative, first-order ADAA, short-interval Gauss-Legendre fallback, DC
blocker, sample guards and real-time state layout. The ECC83/12AX7 and 6SN7
blend is gently re-voiced for a little more even-harmonic warmth: blend 0.28
to 0.32, high-mu asymmetry 0.032 to 0.042, and medium-mu asymmetry 0.060 to
0.074. The small-signal fundamental gain remains exactly unity; the additional
second harmonic is about 32% higher in the linear-knee region, while remaining
subtle in absolute terms (about 0.85% at a 0.30 peak input to the valve).
No parameter, UI mapping, latency, oversampling, allocation, or per-sample
transcendental operation is added. The updated independent valve regression
checks the primitive/transfer relationship, ADAA against quadrature, short
intervals at every knee, and the new second-harmonic/level-neutrality target.
This is a controlled DSP voicing change, not a claim of measured hardware
component-level emulation.

# StrattTrack tone controls (1.7.0)

## Drive automation integration (1.7.9)

The Drive/Circuit stage retains the previous smoothed Drive value alongside the previous input sample. For material parameter movement, it integrates the time-varying rational transfer along the linear input/Drive trajectory using bounded five-point Gauss–Legendre quadrature. Each interval is subdivided according to signal magnitude and split at input zero crossings because the transfer contains |x|; the maximum subdivision count is fixed at 64. When Drive is steady, the analytic antiderivative ADAA remains in use with the interval-midpoint parameter, preserving the established static transfer and low-cost path. No per-sample transcendental calls, allocation, locks, I/O or added latency are introduced. A compiled regression compares automated intervals against independent high-resolution Simpson integration over normal and hot signal levels.

## Recursive DSP state hardening (1.7.8)

The shared second-order Butterworth section now flushes its output and both transposed-direct-form delay states below 1e-30 after finite-value checks. StrattTrack's variable-order Cleansweep first-order memory and biquad sections use the same threshold. Circuit ADAA's previous-sample memory and output, plus the permanent valve residual/DC-blocker states, are flushed at the same boundary. This extends the 1.7.7 protection beyond the StrattTrack-local biquad bank and the already-protected Airwindows Console7 stage. The threshold is over 150 dB below normalized full scale; it does not change ordinary audible samples or coefficient design. CI includes a compiled impulse-tail regression for shared Butterworth and Cleansweep filters.

## Recursive biquad denormal suppression (1.7.7)

After finite-value validation, the StrattTrack biquad recurrence flushes `y`, `z1` and `z2` to exact zero when their magnitude is below 1e-30. This threshold is far below the normalized audio floor and does not alter ordinary signal values or coefficient design. It prevents long decays and near-silence from leaving subnormal recursive state on ARM CPUs. The standalone helper test verifies signed subnormals, values around the threshold, finite ordinary values, NaN and infinity; the source contract test verifies that the active biquad path uses the helper.

## RBJ coefficient precision (1.7.6)

Pultec resonant boost and Warmth shelves now compute frequency, trigonometric, gain and normalization intermediates in double precision before the validated float storage boundary. The filter topology and parameter behavior are unchanged. Independent response and Jury/Schur stability checks cover 8–384 kHz, including the 0.45 × sample-rate design boundary.

## Rapid Cleansweep order automation (1.7.5)

HP/LP order changes are applied only when the previous old/new crossfade has settled. If another order value is requested during an active transition, the active order is held and the latest requested value is queued; this prevents the next update from replacing the shadow filter and abruptly dropping the audible blend. The existing one-pole fade uses a 10 ms time constant (rather than a fixed 10 ms completion window); cutoff automation continues during the transition, and steady-state processing cost is unchanged.

## Host-block-size-independent control smoothing (1.7.4)

Dynamics thresholds, gate range, compressor ratio and makeup, Drive, and the Pultec control bank now advance at a bounded 64-frame cadence. Their 10 ms one-pole smoothing no longer uses the entire host callback as one update, so a large callback cannot turn a nominal 10 ms glide into an abrupt control step. Pultec filter coefficients and the compressor ratio lookup table refresh at the same bounded cadence. Regression coverage compares real compressor-makeup automation at 32-, 128- and 512-frame host block sizes.

## Exact 8 kHz boundary and graphic-EQ band availability (1.7.3)

Console7 treats 8 kHz as a valid sample rate, matching StrattTrack's `prepare()` contract. The 16-band graphic EQ retains all parameter values for project compatibility, but bands with nominal centres above 0.49 × sample rate contribute unity gain until a higher sample rate can represent them; they are not collapsed onto one shared clamped centre.

## Sample-rate-safe high-frequency smoothing (1.7.2)

The fixed 18 kHz valve-residual smoothing pole and selectable 5/10/20 kHz Pultec HF-attenuation smoothing pole are capped at 0.45 × the active sample rate before coefficient calculation. This keeps both one-pole stages below Nyquist at low supported rates (including 8 kHz) while preserving their intended response at 44.1/48/96 kHz and above.

- Warmth is a complementary broad contour: +1.5 dB maximum low shelf at 180 Hz and −1.25 dB maximum high shelf at 10 kHz.
- Clarity reduces low-mid masking by up to 1.5 dB at 280 Hz (Q 0.75) and adds up to 1.75 dB presence at 3.2 kHz (Q 0.80).
- Each pair is stereo-linked and implemented as four independent per-channel RBJ biquads. The controls are smoothed over 10 ms and coefficients refresh at the established 64-frame cadence.
- Both controls default to 0%, where all four filters have unity transfer. They are appended after the transient Comp GR parameter; all prior parameter IDs/indices and the six MPC Sample Knob FX mappings remain unchanged.
- The response is a deliberately restrained clean-room tonal contour; it is not claimed to emulate a specific analogue circuit or commercial plugin.

## Console7 denormal-state hardening (1.5.3)

The shared Airwindows Console7 input stage flushes recursive biquad and ADAA-history values below 1e-30 to exact zero. This avoids subnormal slowdowns on ARM during long decays and near-silence; the threshold is far below the representable audio floor and does not alter audible programme material. Existing non-finite recovery, bounded input, Airwindows MIT attribution and the EQ coefficient-stability guard remain intact. A dedicated compiled C++ regression exercises Console7 across 8–384 kHz, five fader positions, sustained tones, malformed host samples and recovery.


# StrattTrack DSP notes

## Shared HP/LP filter standard (1.1.2)

StrattTrack and StrattPultek use the same TwoPoleButterworth implementation from framework/dsp/two_pole_filter.h. Both use second-order Butterworth high-pass and low-pass sections (Q=1/sqrt(2)), RBJ bilinear-transform coefficients designed in double precision, a 10 ms logarithmic cutoff glide and 64-frame coefficient refresh. HP range is 20–1000 Hz and LP range is 1000–22000 Hz; coefficients are bounded to 0.45 × sample rate. Invalid input/output resets only the affected filter state. The sections are cascaded HP then LP before the Pultec and 16-band graphic EQ stages.

## Signal path and algorithms
- Input gain consolidation: Preamp is the only active user input-gain stage. The former `input` ID remains as a hidden, non-automatable zero-range compatibility slot at index 1; it is not read by the DSP.
- Preamp: linear dB gain with sample-rate-invariant smoothing and finite input guards.
- Polarity and pan: 10 ms block-compensated smoothing avoids abrupt polarity/pan discontinuities; equal-power input pan maintains constant summed source power.
- HP/LP: shared second-order Butterworth sections (Q=1/sqrt(2)), bilinear-transform coefficients, 10 ms logarithmic smoothing and 64-frame coefficient refresh.
- Pulse Techniques EQP-1A stage (after filters, before the 16-band graphic EQ):
  - LF boost and attenuation use first-order low shelves with selectable 20/30/60/100 Hz turnovers.
  - The attenuation turnover is offset by sqrt(2), matching the approximately half-octave higher corner visible in EQP-1A3 response sweeps.
  - A broad LF boost/attenuation interaction bell approximates the measured combined lift-and-dip contour; its depth is bounded and saturating, centred at 10× the selected LF frequency.
  - HF boost uses an RBJ peaking section at 3/4/5/8/10/12/16 kHz; Q maps from 1.60 (sharp) to 0.45 (broad); the maximum peak gain is reduced by 9 dB from sharp to broad, matching the published measurement comparison.
  - HF attenuation is a first-order high shelf at 5/10/20 kHz.
  - Controls are smoothed in log-frequency or linear gain space; coefficients refresh at the bounded 64-frame cadence; filter memory is per channel.
- Gate threshold/range, compressor threshold/ratio/makeup and circuit drive use 10 ms control smoothing advanced in bounded 64-frame chunks, independent of host callback size; dynamics thresholds and makeup glide in dB space before conversion to linear amplitude. The compressor curve LUT is rebuilt only when the smoothed ratio changes at that cadence, avoiding abrupt gain-computer changes without adding per-sample transcendental math.
- Graphic EQ: sixteen stereo-linked RBJ peaking/bell biquads at fixed centres 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300 and 8000 Hz; each is ±12 dB and unity at 0 dB. Gain-adaptive proportional-Q is now designed in octave bandwidth rather than by linearly interpolating Q: a smoothstep focus curve moves from 1.9 octaves at small moves toward the unchanged per-band fractional-octave width profile at ±12 dB. The RBJ bilinear-transform relation `1/Q = 2 sinh((ln 2 / 2) BW ω0 / sin ω0)` converts this bandwidth to Q with sample-rate and centre-frequency warping; bandwidth is additionally limited by the available Nyquist margin. This preserves symmetric boost/cut and broad low-level tone shaping while giving high-gain corrections a predictable band-relative width. Gain smoothing is 10 ms and coefficients refresh every 64 frames. The former four-band filter objects, parameter definitions and processing path are removed. The Graphic EQ contains only its sixteen gain controls.
- Dynamics: linked-stereo peak sensing, independent exponential gate/compressor detectors, 3 dB gate hysteresis, sample-count gate hold, user-controlled gate attack/release, 6 dB soft-knee compressor law, parallel compressor blend and post-reduction makeup.
- Circuit: bounded rational Drive/Circuit colour is parallel-blended and fully bypassed at 0%; the separate fixed ADAA valve-inspired stage and 3 Hz DC blocker remain active independently after the blend.
- Output: tone-neutral master trim and smoothed stereo balance.

## Verification equations
CI independently checks Butterworth corner magnitude, neutral RBJ peak response, equal-power pan identity, 6 dB soft-knee compressor ratio, one-pole time constant, DC-blocker zero at DC, Pultec shelf endpoints, neutral Pultec transparency, bounded LF interaction, parameter identity and stage order.

## References
- Pulse Techniques, EQP-1A product specifications: https://pulsetechniques.com/products/tube-equalizers/eqp-1a/
- Pulse Techniques, EQP-1A3 history and bass boost/attenuation interaction: https://pulsetechniques.com/
- Sound On Sound, Pulse Techniques EQP-1A review, including Audio Precision frequency-response sweeps for bass boost/cut, HF boost and HF attenuation: https://www.soundonsound.com/reviews/pulse-techniques-eqp-1a
- Robert Bristow-Johnson, Audio EQ Cookbook: https://www.w3.org/TR/audio-eq-cookbook/
- Giannoulis, Massberg and Reiss, Digital Dynamic Range Compressor Design—A Tutorial and Analysis, JAES 2012: https://aes.org/publications/elibrary/elibrary-page/?id=16354

No third-party DSP source code is copied. This original digital response model is curve-informed, not an exact component-level reconstruction; published plotted sweeps do not provide raw complex transfer data for every potentiometer position or hardware unit.

## Continuous invisible valve stage

StrattTrack now uses the same fixed triode-inspired valve stage as StrattPultek 1.9.9:
a C2-continuous soft knee, an asymmetric even-harmonic term, first-order ADAA using
closed-form antiderivatives, a stable short-interval expansion/quadrature fallback,
and a 3 Hz DC blocker. It is permanently active, has no parameter or UI mapping,
and is independent of the user-controlled Drive/Circuit Mix. It follows the
channel-strip tone and dynamics stages and precedes the final tone-neutral Output master gain.

The intended result is subtle harmonic density, gentle peak rounding and a
slightly richer midrange without an audible level jump or uncontrolled DC offset.
This is a deterministic triode-inspired nonlinear model, not a component-level
simulation of a specified valve, transformer or measured circuit. ADAA reduces
waveshaper aliasing but is not a claim of zero aliasing; host-simulator renders
and hardware listening remain necessary validation.



## Host-state and sample-rate hardening (1.1.1)

The reset/prepare path now validates every restored continuous control before seeding its smoother and clamps all choice indices before table lookup. This matters because a non-finite value stored by a host or restored project can otherwise poison a one-pole smoother: once its internal state becomes NaN, later valid automation cannot recover it. The shared smoother also rejects non-finite state, targets and coefficients defensively. The active sample rate is constrained to the supported 8–384 kHz range, with a 44.1 kHz fallback for malformed host input, before the Console7 filter and valve DC-blocker coefficients are prepared. Parameter IDs, parameter order, preset values and signal-path topology are unchanged.

## Airwindows Console7 input console stage

After the Input page's Preamp, Phase L/R, M/S inversion and dual-input Pan L/R matrix, the signal passes through a Console7Channel-derived stereo input console. Its Airwindows reference control is retained as a single **Fader** control (0.000–1.000; default 0.772). It reproduces the reference channel topology: 20 kHz low-pass (Q=1.618), the original nonlinear gain law (Fader × 1.2720196495, gain cubed before the transfer and divided by gain afterwards), and the original 80:20 Spiral/Density transfer. The control is smoothed over 1.5 ms and Console7 is processed independently on the two panned stereo channels before the Imager, filters, EQ and dynamics stages.

For the MPC ARM real-time budget, the trigonometric transfer is replaced by its degree-21 convergent polynomial (maximum static-curve error below 1.5e-7 over the clipped ±1.097 domain) and first-order antiderivative antialiasing. This preserves the Airwindows curve to numerical precision while reducing alias foldback; it is intentionally not bit-identical to the original non-antialiased VST. The original Airwindows Console7Channel source is MIT licensed; this implementation is an attributed adaptation, not a binary/source copy of the VST wrapper. The channel stage is used here as a single-plugin insert; the full multitrack Console system's separate buss decode/summing stage is not represented.

### What engineers seek from a console path

A console pass is generally used for coherent summing, subtle harmonic/intermodulation density, gentle peak rounding, a little dynamic softening and a more cohesive spatial impression while retaining source identity, transient intelligibility and tonal balance. The selected Console7 channel curve contributes this controlled nonlinear density; no noise, arbitrary EQ tilt or aggressive compression is added. The pre-existing valve stage remains a separate output coloration stage with its own analytic ADAA transfer and DC blocker, so the input-console emulation does not replace or bypass it.


## Per-sample control smoothing correction (1.1.3)

The 10 ms control one-pole coefficient is now calculated for one sample, because every `Smooth::next()` call occurs inside the sample loop. The previous coefficient was calculated for the entire host block and then reused for every sample, making parameter transitions block-size dependent and up to the block length faster than intended. The corrected coefficient is `alpha = 1 - exp(-1 / (0.010 * fs))`; after 10 ms the smoother reaches approximately 63.2% of a step at 44.1, 48 and 96 kHz, independently of whether the host processes 32, 128 or 512 frames per call. This affects control trajectories only; steady-state EQ, dynamics, gain curves, parameter identities, presets and signal-path topology are unchanged.


## Input stereo field controls (1.1.6)

- Invert L-R: smooth M/S-domain exchange; Mid is invariant and Side is multiplied by cos(πt), yielding exact normal/swapped endpoints without a mono-level bump. It is separate from L/R polarity inversion.
- Width: M=(L+R)/2, S=(L−R)/2, decode L=M+wS, R=M−wS. 100% is unity; 0% collapses to mono; values above 100% amplify only existing Side content.
- Correlation: 50 ms exponentially weighted estimates of E[L²], E[R²] and E[LR], normalized to rho=E[LR]/sqrt(E[L²]E[R²]). The 0–100% amount attenuates Side proportionally to max(0,−rho). This is a negative-correlation safeguard, not phase alignment, delay estimation, a display meter, or a guarantee of compatibility.
- Bass Mono: one-pole low-pass extraction of Side below a 20–400 Hz cutoff, then removal of that low band from Side. Mid remains intact; cutoff is smoothed and filter state is per instance.
- Controls are smoothed; no allocations, locks, logging or I/O are introduced in process().

Engineering basis: mid/side and mono-sum behaviour are described by iZotope's M/S processing guide and PatchLab's stereo/mono notes; negative correlation and low-frequency centering are discussed by sonible's mono-compatibility guide and Sweetwater's phase-meter reference. These controls do not replace auditioning the actual mono fold-down.


## Click-safe polarity switching (1.1.6)

Phase L/R are polarity inversions (0°/180°), not continuous phase rotation controls. A parameter change now commits at the first per-channel zero crossing after valid previous-sample history has been seeded, preserving full amplitude and avoiding the artificial 10 ms cancellation trough caused by linearly smoothing +1 to -1. The initial reset value is never treated as a real crossing. For DC or near-DC material without a crossing, a 20 ms bounded wait switches to a 1 ms one-pole fallback. The previous sample, requested polarity, wait counter and fallback state are independent per channel and reset deterministically. No allocation, locks, trigonometric operations or I/O are added to the sample path.


## Sample-rate-invariant gain smoothing (1.2.0)

Output master trim, Preamp and parallel circuit mix now use an explicit one-pole coefficient derived from the actual sample rate, giving each control the same 10 ms time constant at 44.1, 48 and 96 kHz (and other supported rates). The smoother API no longer has a hard-coded per-sample default, so future call sites must choose a rate-correct coefficient explicitly. Console Fader retains its intentional 1.5 ms response; block-rate controls refresh at a bounded 64-frame cadence with sample-rate-correct 10 ms smoothing, independent of host callback size.

The StrattTrack contract test verifies the sample-rate-derived one-sample coefficient against the 10 ms response at 44.1, 48 and 96 kHz and enforces explicit coefficients at all gain-control smoother call sites.


## Compressor transfer accuracy and headroom (1.2.1)

The compressor's static gain-computer lookup now uses a 1,024-interval fourth-power overdrive grid spanning 1× to 8,388,608× threshold (approximately +138.5 dB). The denser grid near unity resolves the hard-knee transition accurately, while its extended upper range prevents the compressor ratio from flattening prematurely on hot signals. The sample loop maps the normalized detector overdrive with two square roots and table interpolation; it performs no per-sample logarithm or power operation. Independent numerical checks cover ratios from 1:1 through 20:1 across the full table range, with maximum relative interpolation error below 0.2%. The plugin binary and manifest version are incremented to 1.2.1; parameter identity, order, presets, state compatibility and signal-path order are unchanged.


## Independent serial Cleansweep filter bank (1.2.2)

The existing HP/LP Butterworth filters are unchanged. A second, independently enabled HP/LP bank is inserted immediately after them and before Pultec/channel EQ. Each side has its own 20–11 kHz / 20–22 kHz cutoff, 1–6 order selector and 10 ms smoothed enable transition. Order N uses the standard Butterworth pole decomposition: Qk = 1 / (2 sin((2k+1) pi/(2N))). RBJ bilinear-transform sections are designed in double precision at 64-frame control intervals, with the real-pole section prewarped so the analog corner maps to the digital -3 dB point. This produces 6, 12, 18, 24, 30 or 36 dB/octave Butterworth slopes. The stage is off by default and its state continues tracking the signal while bypassed, avoiding stale-state transients on activation.

The implementation provides the bx_cleansweep Pro Butterworth order family as a compact MPC-ARM-friendly clean-room design; it does not claim the proprietary Anti-Crush algorithm or reproduce the Pro-only Bessel, Chebyshev I/II, elliptic or resonant-Butterworth modes. The original HP/LP pair, EQ/dynamics stages, Console7 and MPC Sample Q-Link assignments remain otherwise unchanged. LF and HF parametric EQ bands are now bell sections (fixed Q=0.7071), matching the LM/HM bell topology. Output master gain is the only final level control; Out Pan is placed before it and redundant Fader is removed.


## Cleansweep order-transition refinement (1.2.3)

When an HP or LP order changes, the old per-channel filter instance is retained as a shadow state and crossfaded against the new cascade over the existing 10 ms sample-rate-aware one-pole smoother. The 10 ms value is its time constant, not a fixed completion duration. Further order requests are queued until the current crossfade reaches its completion threshold; the latest requested order is then applied in a new transition. Newly activated pole sections are reset before use; cutoff-only changes do not reset state. The shadow filter is evaluated only during the transition, keeping steady-state CPU cost unchanged.


## Reference and scope

The [official Brainworx bx_cleansweep Pro manual](https://files.plugin-alliance.com/products/bx_cleansweep_pro/bx_cleansweep_pro_manual.pdf) documents Butterworth, Bessel, Chebyshev I/II, Elliptic and Resonant Butterworth modes, each with order and type-dependent parameter behavior. StrattTrack 1.2.3 implements the independent Butterworth 1st–6th-order family with cutoff and enable per side; the other four/five prototype variants, type-dependent ripple/selectivity/resonance controls, analyzer and proprietary Anti-Crush are explicitly outside this implementation's scope.


## Input gain consolidation (1.2.4)

The separate −24 to +24 dB Input trim and its gain multiplication have been removed. Preamp is the only active user input-gain stage before Console7. The former `input` parameter ID remains as a hidden, zero-range, non-automatable compatibility slot at index 1, preserving the 50-parameter VST order and factory-program layout without an active UI control or audio-path read. The compressor's 8,388,608× lookup ceiling is retained as conservative headroom for combined EQ peaks; its 1,024-interval accuracy is independently verified across ratios 1:1–20:1 with less than 0.2% relative interpolation error.


## Documentation/implementation contract correction




## StrattTrack 1.2.6 — parametric EQ automation refinement

The four channel-EQ bands now advance their 10 ms parameter smoothers and recalculate RBJ coefficients every 64 frames, matching the existing HP/LP refresh cadence. Previously, LF/LM/HM/HF coefficients were updated only once per host callback; with a 512-frame callback this produced comparatively coarse control steps during fast automation. The revised cadence reduces zipper-like modulation while preserving the static response, neutral gain, parameter IDs/order, factory programs, signal-path position and MPC Sample mapping. The one-pole coefficient for each update uses the actual chunk length N: `α = 1 − exp(−N/(τ·fs))`, with τ = 10 ms, so partial final chunks and variable host block sizes retain the intended time constant.


## StrattTrack 1.2.7 — hybrid triode voicing

The fixed valve stage stays permanently active in its original position after Drive/Circuit blend and before output balance/master trim; no parameter or UI mapping is added. The original single asymmetric waveshaper is refined into a normalized two-branch model: 72% ECC83/12AX7-like high-mu response and 28% 6SN7-like medium-mu response. Separate asymmetry constants (0.032, 0.060) and a 1.18 knee scale provide a gently earlier second branch; the combined small-signal slope remains unity. These are curve-informed electrical-family references, not measured Mullard/Telefunken/RCA unit captures or a full voltage-domain netlist.

For the base soft knee F(x)=sgn(x)[1+t−t³+0.5t⁴], t=|x|−1, with linear and bounded outer branches, T(x)=F(x)+ηF(x)². The hybrid transfer is H(x)=(1−w)T₁(x)+wT₂(kx)/k (w=0.28, k=1.18). Its exact antiderivative is A(x)=(1−w)[G(x)+η₁J(x)]+w[G(kx)/k²+η₂J(kx)/k²], where G'=F and J'=F². First-order ADAA evaluates [A(xₙ)−A(xₙ₋₁)]/(xₙ−xₙ₋₁); very short intervals use an exact quadratic closed-form path when both samples remain inside the two linear branches, and a constant fast path on same-polarity plateaus; remaining short intervals use five-point Gauss–Legendre quadrature split at both branches' knees and zero, avoiding cancellation while remaining exact for each degree-eight polynomial segment.

Only the nonlinear residual is softened: an 18 kHz one-pole memory filters 72% of the residual and 28% remains direct. The linear small-signal path remains unity and the per-channel DC blocker remains at 3 Hz. The filter coefficient is prepared outside the sample loop; all state is per channel. No allocation, lock, I/O or per-sample transcendental operation is introduced. This is an original voicing approximation; subjective claims require listening tests on representative material and physical MPC hardware.

### Valve references and electrical anchors

Sound descriptions are circuit/application tendencies, not guarantees: bias, load line, feedback, transformer, supply and operating class dominate the measured result.

- **Mullard ECC83 / 12AX7, high-mu small-signal dual triode:** μ≈100, rₚ≈62.5 kΩ, gₘ≈1.6 mA/V; representative point Vₐ=250 V, Vg=−2 V, Iₐ≈1.2 mA; heater 6.3 V/300 mA or 12.6 V/150 mA; maximum plate voltage 300 V, plate dissipation ≈1 W/section. Classic high-gain preamp type; selected for articulate gain-stage asymmetry.
- **Telefunken ECC83 / 12AX7:** same nominal type parameters (μ≈100, gₘ≈1.6 mA/V, rₚ≈62.5 kΩ); cited example: 250 V plate, −2 V grid, 1.2 mA plate current, 300 V maximum plate voltage and 1 W plate dissipation. Brand reputation for consistency/low noise does not imply a different nominal transfer law.
- **RCA 6SN7GT, medium-mu twin triode:** μ≈20 (gₘ≈2.6 mA/V × rₚ≈7.7 kΩ), gₘ≈2.6 mA/V, rₚ≈7.7 kΩ; typical point about 250 V plate, −8 V grid and 9 mA; heater 6.3 V/0.6 A. Lower amplification factor and plate resistance suit moderate voltage-gain/driver duties.
- **Mullard ECC82 / 12AU7, medium-mu dual triode:** μ≈13, gₘ≈1.7–3.0 mA/V; at 250 V plate and −8.5 V grid, Iₐ≈8.5–11.5 mA; heater 6.3 V/300–350 mA or 12.6 V/150–175 mA; maximum plate voltage 300 V, dissipation 2.75 W/section. Useful lower-gain, higher-current buffer/driver reference.
- **Mullard EL34, audio output pentode:** heater 6.3 V/1.5 A, 25 W anode dissipation; at 250 V plate/screen and −12.2 V grid, Iₐ≈100 mA, gₘ≈11 mA/V, rₚ≈15 kΩ. Mullard push-pull distributed-load data gives 20 W at 0.35% THD or 34 W at 2.5% at its stated 430 V conditions; a power-stage rather than preamp reference.
- **RCA 6L6GC, beam-power output valve:** heater 6.3 V/0.9 A; typical Class-A₁ point 250 V plate/screen, −14 V grid, Iₐ≈72 mA, gₘ≈6 mA/V, rₚ≈22.5 kΩ; maximum plate dissipation 30 W. Contrasting output-stage power/overdrive envelope.

ECC83 and 6SN7 families are the two selected small-signal curve anchors; ECC82, EL34 and 6L6GC are documented alternatives, not claimed as simulated by this stage.

References:
- Dempwolf & Zölzer, “A Physically-Motivated Triode Model for Circuit Simulations,” DAFx-11: https://dafx.de/paper-archive/2011/Papers/76_e.pdf
- N. Koren, “Improved vacuum-tube models for SPICE simulations,” Glass Audio 8(5), 1996.
- Mullard ECC83 / 12AX7 characteristics: https://www.worldradiohistory.com/Archive-Electronics/60s/60/Electronics-1960-10-21.pdf
- Telefunken ECC83-TK specifications: https://www.bhphotovideo.com/c/product/1502640-REG/telefunken_matched_quad_of_ecc83_tk.html/specs
- RCA Receiving Tube Manual RC-22, 6SN7GT: https://w5jgv.com/downloads/RC-22.pdf
- Mullard ECC82 / 12AU7: https://shop.ehx.com/catalog/tubes-specs/12AU7Mullard.pdf
- Mullard EL34: https://tubedata.tubes.se/sheets/129/e/EL34_Mullard.pdf
- RCA 6L6GC: https://www.robkalmeijer.nl/techniek/electronica/datasheets/6/6l6gc.pdf


## StrattTrack 1.2.9 — stereo image refinement

- **Phase L/R:** retain discrete polarity inversion committed at the next valid zero crossing, with a bounded 20 ms wait and 1 ms fallback for DC-like material; this follows the practical polarity-switch function documented for the Maselec MTC-1X without pretending to be continuous phase rotation.
- **Invert L-R:** keep the Mid component invariant and use a raised-cosine Side sign transition; update its 10 ms glide at 64-frame intervals so host block size does not dictate automation granularity.
- **Width:** preserve the transparent M/S law and exact mono fold-down (`M` is unchanged for every width); refresh the control every 64 frames. This follows the Maselec mono-preserving image principle and the Drawmer 1976's dedicated width stage, while avoiding an undocumented loudness normalization that would change the centre signal.
- **Pan:** retain the trigonometric equal-power law (`gL²+gR²=1`) and refresh input/output pan coefficients every 64 frames with elapsed-frame smoothing, reducing block-edge zippering on 512-frame host callbacks.
- **Bass Mono:** replace the first-order Side subtraction with a dedicated second-order Butterworth high-pass on Side (12 dB/octave, 20–400 Hz), coefficient-updated every 64 frames; Mid is untouched. This is a clean digital analogue of the Maselec MTC-1X elliptical low-frequency Side reduction and Drawmer 1976's recommendation to keep the low band narrow/mono, not a claim of circuit-level replication.

The 50 parameter IDs/order, UI, presets and MPC Sample mappings remain unchanged.

## StrattTrack 1.2.8 — correlation confidence floor

The broadband normalized correlation estimate remains
`rho = E[LR] / sqrt(E[L²] E[R²])`, with 50 ms exponential averaging.
The negative-correlation side safeguard is now gated unless both channel
mean-square estimates exceed `1e-9` (−90 dBFS RMS for normalized float audio).
This prevents quantization residue and near-silence from being treated as a
reliable stereo relationship and spuriously attenuating Side. The gate does not
alter audible programme above the floor, the M/S matrix, Width law, mono sum,
or any parameter identity. It is a confidence floor, not a phase-alignment
algorithm or a replacement for listening to the mono fold-down.

### Hardware design references and target principles

- **SPL Stereo Vitalizer Mk2-T** — inter-channel phase-derived stereo expander; its
  manufacturer-published specifications include 10 Hz–100 kHz (−3 dB), 0.0019%
  THD+N, 121 dB dynamic range, −99 dBu A-weighted noise, balanced XLR/TRS I/O.
  Its manual explicitly recommends goniometer/mono checks at aggressive settings.
  https://spl.audio/de/alle-technischen-daten/?post_id=17918
  https://www.spl.audio/wp-content/uploads/stereo_vitalizer_mk2_9526_manual.pdf
- **Drawmer 1976** — three independent low/mid/high width and saturation bands,
  M/S width processing, 70 Hz–1.5 kHz and 800 Hz–15 kHz crossovers; manufacturer
  specs list 20 Hz–20 kHz ±0.2 dB, crosstalk below −75 dB at 1 kHz and 0.007% THD+N
  at 1 kHz (0 dB ref +4 dBu). Its manual warns that width changes band level and
  supplies band-level compensation.
  https://www.drawmer.com/products/70s_series/1976_three_band_saturation.php
  https://drawmer.com/uploads/manuals/1976_operators_manual.pdf
- **Dangerous Music S&M** — analog M/S encode/insert/decode matrix for separate
  centre and side processing; manufacturer specs: 1 Hz–100 kHz ±0.1 dB,
  THD+N below 0.002%, IMD60 4:1 below 0.002%, M/S separation −78 dB,
  dynamic range 108 dB, +23 dBu maximum input.
  https://www.dangerousmusic.com/product/s-m
- **Maselec MTC-1X** — mastering image section with an elliptical filter that
  folds non-correlated low-frequency content toward mono and a two-step stereo
  width control; its manual states that these image functions preserve the mono
  signal. The available manual copy is secondary-hosted, so values are not
  represented here as manufacturer-verified electrical specifications.
  https://studyres.com/doc/7801228/mtc-1x---maselec

### Mathematical and psychoacoustic acceptance criteria

Use the explicit M/S convention already used by StrattTrack:
`M=(L+R)/2`, `S=(L-R)/2`, `L'=M+wS`, `R'=M-wS`.
Therefore `(L'+R')/2=M` for every finite width `w`: widening must not change
the mono fold-down. Width 0% is mono, 100% is unity reconstruction, and 200%
doubles Side without inventing Side for a dual-mono input. The normalized
correlation coefficient is bounded to [−1,+1]; +1 means identical channels,
0 means uncorrelated channels, and −1 means polarity-opposed channels.
The input pan uses the equal-power law `gL=cos((p+1)π/4)`,
`gR=sin((p+1)π/4)`, so `gL²+gR²=1`. The Bass Mono side filter is a second-order
Butterworth high-pass: its magnitude is 1/sqrt(2) at the selected cutoff and
approaches zero below cutoff at 12 dB/octave. The polarity switch remains a discrete
0°/180° inversion committed at a zero crossing, with a bounded 1 ms fallback
for DC-like material; it is not described as continuous phase rotation.

Reference foundations:
- Wickelmaier & Choisel, AES, M/S-based stereo-width manipulation and listening tests:
  https://www.mathpsy.uni-tuebingen.de/wickelmaier/pubs/WickelmaierChoisel2005AES.pdf
- CMU, loudness concepts and equal-power panning laws:
  https://www.cs.cmu.edu/~music/icm-online/readings/panlaws/
- Audio Engineering Society, stereo imaging and perception literature:
  https://aes.org/


Stereo-image references for 1.2.9:
- Maselec MTC-1X operator manual: phase invert, mono-preserving width, and elliptical low-frequency Side filtering: https://studyres.com/doc/7801228/mtc-1x---maselec
- Drawmer 1976 operator manual: independent low/mid/high width, gain compensation, mono auditioning and advice to keep lows mono: https://drawmer.com/uploads/manuals/1976_operators_manual.pdf
- Dangerous Music S&M: analogue M/S encode/insert/decode architecture and channel separation specification: https://www.dangerousmusic.com/product/s-m
- CMU equal-power pan law derivation: https://www.cs.cmu.edu/~music/icm-online/readings/panlaws/


## Mono Compatibility (1.3.0)

Mono Compatibility is the final stereo-image stage immediately before the permanent valve stage, after filters, EQ, dynamics and Drive/Circuit. Its dedicated 50 ms normalized L/R correlation estimator therefore measures the signal that is about to enter the valve. Off leaves Side unchanged. Auto uses an adjustable threshold T (0–100%, interpreted as rho threshold −T/100); at or below that threshold, Side gain ramps linearly to zero at rho=−1. Full sets Side gain to zero, yielding dual mono at the valve input. The protection gain is smoothed over 10 ms and Mid is never changed. Auto reduces correlation-related mono risk but does not mathematically guarantee compatibility for every subsequent nonlinear or time-varying process. Out Pan remains downstream and is not constrained by this protection.


## StrattTrack 1.3.1 — valve-stage fault containment

The fixed hybrid ADAA stage now treats a non-finite input as a local state fault: it clears the previous driven sample, nonlinear-residual low-pass memory and DC-blocker memory, marks the previous input history invalid, and outputs zero for that sample. Finite samples are bounded to ±64 before the nonlinear antiderivative is evaluated. This prevents NaN/Inf propagation and limits pathological upstream excursions without changing normal programme levels, parameter identity, signal-path order or the nominal valve curve. A dedicated independent regression test differentiates the hybrid primitive, checks the ADAA divided difference against split five-point Gauss–Legendre quadrature across every knee, and exercises short intervals around the branch boundaries.


## Adaptive proportional-Q 16-band graphic EQ (1.5.0)

The graphic EQ uses a serial minimum-phase IIR cascade of sixteen gain-dependent proportional-Q peaking biquads. Fixed centres: 250 / 315 / 400 / 500 / 630 / 800 / 1k / 1.25k / 1.6k / 2k / 2.5k / 3.15k / 4k / 5k / 6.3k / 8k Hz. Q rises linearly with absolute slider travel from 0.707 near 0 dB to 2.146 at ±12 dB, so gentle moves remain broad and stronger corrections focus automatically. Boost and cut are symmetrical; 0 dB remains an exact unity transfer. Each band is gain-only (−12 to +12 dB), with sample-rate-aware 10 ms smoothing and coefficient recalculation every 64 frames. No FIR latency or per-sample coefficient math is used. The old four-band filter objects, parameter slots and active DSP path are removed completely. See `GRAPHIC-EQ-RESEARCH.md`.


## Adaptive graphic-EQ bandwidth and Q (1.5.1)

For band centre `f0`, sample rate `Fs`, digital radian frequency `ω0 = 2πf0/Fs`, and bandwidth `BW` in octaves, the RBJ bilinear-transform mapping is `Q = 1 / (2 sinh((ln 2 / 2) BW ω0 / sin ω0))`. This is the frequency-warp-correct conversion from octave bandwidth to the peaking-biquad Q parameter; using the analog approximation without `ω0/sin(ω0)` would make high bands progressively wider as they approach Nyquist. The adaptive target bandwidth is `BW(g) = BWbroad + (BWnarrow − BWbroad) s(t)`, with `t = clamp(|g|/12,0,1)` and `s(t)=t²(3−2t)`. `BWbroad=1.9` octaves gives Q≈0.707 at low frequencies in the low-frequency limit; `BWnarrow` is calculated from geometric midpoints between adjacent fixed centres. Both bandwidth endpoints are capped by `2 log2(Fs/(2f0))`, so a band close to Nyquist cannot request an impossible symmetric upper/lower span. The gain sign is excluded from the law, ensuring identical bandwidth for equal-magnitude cuts and boosts. Q and coefficients are calculated at the existing bounded 64-frame refresh, not per sample; the 10 ms gain smoother and independent left/right filter states remain intact.


## Drive/Circuit antiderivative antialiasing (1.6.0)

The Drive/Circuit path preserves its bounded rational transfer f(x)=x/(1+k|x|), where k=0.22d(1+5d), and now evaluates the first-order ADAA interval average. Its even primitive is F(x)=(k|x|−ln(1+k|x|))/k², with the continuous k→0 limit x²/2. The log is evaluated by frexp range reduction and a short atanh polynomial, not a per-sample logarithm; a cancellation-safe series handles small arguments and near-identical samples use the midpoint limit. Stereo channels own independent history, non-finite samples clear that history, and inputs are bounded to ±64. Existing Drive smoothing and the exact 0% Circuit Mix bypass are preserved. This reduces nonlinear foldback without oversampling latency, but does not claim zero aliasing or analogue hardware identity.

CI independently differentiates the primitive, compares interval averages with high-resolution Simpson integration, and checks short-interval and non-finite recovery behaviour.


## Graphic-EQ numerical hardening (1.5.2)

The existing proportional-Q law remains defined in octave bandwidth: (BW(g)=BW_b+(BW_n-BW_b)s(t)), with (t=\mathrm{clamp}(|g|/12,0,1)) and (s(t)=t^2(3-2t)). The digital Q inversion uses the RBJ bilinear-warp term (\omega_0/\sin(\omega_0)), now evaluated in double precision. The peaking-biquad coefficient normalizer also uses double intermediates, then validates the stored float denominator with the second-order Jury conditions (|a_2|<1), (1+a_1+a_2>0), and (1-a_1+a_2>0); non-finite or unstable updates are rejected without replacing the last valid coefficients. This guard applies to the plugin's biquad designs and adds no work to the per-sample audio loop.


## Real-time compressor gain-reduction telemetry (1.6.1)

A non-automatable, transient `Comp GR` telemetry parameter publishes the linked compressor's actual gain coefficient as a positive reduction magnitude, `GR = -20 log10(g_comp)`, clamped to 0–60 dB. It refreshes once per existing 64-frame processing chunk, not per sample; the logarithm therefore adds bounded low-rate work and no per-sample transcendental cost. The value excludes the independent gate gain and compressor makeup, so it isolates the compressor's gain computer. The parameter is appended after all existing controls and is serialized at its default rather than persisting a stale meter reading, and its DYNAMICS-page knob slot sits between Comp Release and Comp Makeup; existing parameter IDs, indices, presets, signal flow and MPC Sample knob assignments remain intact.


## StrattTrack — post-valve Mono Compatibility safeguard

Mono Compatibility now measures the 50 ms normalized correlation **after** the permanent nonlinear valve stage and attenuates Side immediately afterwards, before output balance and master gain. This closes a subtle gap in the earlier placement: a channel-wise nonlinear stage can alter the L/R relationship after an upstream mono-safety decision. The safeguard therefore responds to the signal that actually reaches the output, while preserving Mid at that final point. The 5 ms engagement / 100 ms recovery smoothing remains unchanged. Output Pan stays downstream and can intentionally alter the final mono fold-down when used away from centre. No parameter IDs, serialized state, presets, UI mappings, latency or sample-rate behavior change.


## StrattTrack 1.8.9 — host-block coverage and tail declaration

Process the complete positive `ProcessContext::numFrames` supplied by the host instead of truncating callbacks at 2,048 samples. The existing 64-frame internal chunking still bounds control smoothing and coefficient refresh, including a partial final chunk. The VST metadata now reports an unknown tail (`tailSamples=0`) rather than incorrectly claiming no tail (`1`), because the plugin contains recursive filters and stateful envelope/nonlinear stages. No parameter identity, preset, UI mapping, signal-flow or latency change is made.


## StrattTrack 1.9.8 — exact Imager mono-protection placement

The user-facing Mono Compatibility / Mono Threshold stage now runs only in the Imager block, after Bass Mono and Correlation and immediately before Width, matching the documented signal path. The redundant second correlation detector and Side attenuation after the fixed nonlinear colour stage have been removed. This avoids applying the same user control at a hidden downstream point, retains the existing 20 ms detector and 5 ms/100 ms engage/release smoothing at the intended stage, and leaves the fixed valve coloration, parameter IDs/order, serialized state and preset values unchanged. The UI now separates HP/LP and Cleansweep into a dedicated Filters page, with Pultec EQ and Graphic EQ as separate pages; all eight pages use four-row Q-Link groupings. The control accent is dark blue.


## StrattTrack 1.9.9 — detector tap correction

Let the post-EQ stereo samples be \(x_L[n]\) and \(x_R[n]\). The linked detector input is now \(p[n]=\max(|x_L[n]|,|x_R[n]|)\), sampled after the full HP/LP → Cleansweep → Pultec → graphic-EQ cascade. Both Gate and Compressor use this same post-EQ peak, so their thresholds respond to actual programme level after tone shaping. This corrects the former stale-variable tap without changing the detector envelope equations, attack/release coefficients, gate hysteresis, compressor soft knee, or any parameter/state contract.


## StrattTrack 1.9.10 — graphic-EQ Nyquist margin consistency

The graphic-EQ centre clamp now uses \(f_{max}=0.49F_s\), matching both the explicit band-availability test and the RBJ bell designer. The former 0.45 \(F_s\) clamp was unnecessarily moving the nominal 20 kHz band to 19.845 kHz at 44.1 kHz even though 20 kHz is below the 0.49 \(F_s\) design limit. The corrected centre preserves the advertised frequency while retaining Nyquist headroom and the existing coefficient stability checks.


## StrattTrack 1.9.11 — mono output balance

For a mono host output, the fold-down now uses \(y=(g_Lx_L+g_Rx_R)/2\), where \(g_L\) and \(g_R\) are the same Out Pan balance gains used by the stereo path. This makes the control consistent across host output configurations without changing its stereo law or the final master gain.


## StrattTrack 1.9.12 — Pultec upper attenuation frequency

The one-pole splitter coefficient \(\alpha=\sqrt{d^2+2d}-d\), \(d=1-\cos(2\pi f_c/F_s)\), is stable for the extended \(f_c\le0.49F_s\) range and preserves the exact −3.0103 dB low-pass corner. At 44.1 kHz, the Pultec's 20 kHz high-attenuation choice therefore stays at 20 kHz rather than being clipped to 0.45 \(F_s\). The upper bound remains below Nyquist and the response regression covers all supported sample-rate boundaries.


## StrattTrack 1.9.30 — residual-only Velvet colour

Let the ADAA saturation output be s[n] and the bounded input be x[n]. The colour stage derives only the nonlinear residual r[n]=s[n]-x[n] on the first sample and r[n]=s[n]-(x[n]+x[n-1])/2 thereafter, then applies a 3 Hz DC blocker and a 13.5 kHz one-pole shade to that residual. The final output is y[n]=x[n]+0.48a·LP13.5k(HP3Hz(r[n])), where a is in [0,1]. The former parallel blend x+(LP(s)-x)·0.48a filtered the complete programme and therefore changed the clean fundamental's magnitude/phase response even at infinitesimal levels. Residual-only processing subtracts the exact identity-path ADAA midpoint, preventing the ADAA half-sample phase response from entering the colour path and making added colour asymptotically zero as input level approaches zero, retains the existing even-harmonic ADAA transfer, and leaves the original dry path untouched. The ADAA, DC-blocker and shade states remain channel-local; non-finite recovery and the exact 0% bypass are covered by a compiled C++ regression.

No parameter identity/order, range, display precision, automation mapping, factory preset, Q-Link mapping, host ABI, latency or signal-chain position changes.


## StrattTrack 1.9.31 — Valve residual-only voicing

The hybrid ECC83/6SN7 ADAA output is compared with the identity-path interval average, not the instantaneous sample: for current input x[n] and previous input x[n−1], the linear reference is (x[n]+x[n−1])/2. The nonlinear residual is r[n]=ADAA_Tube(x[n],x[n−1])−(x[n]+x[n−1])/2. The existing 3 Hz DC servo and 18 kHz HF shade operate only on r[n], and the original dry path is summed unchanged with the established 72% shaded / 28% direct harmonic residual. This prevents the DC servo from imposing low-frequency phase shift or attenuation on the complete programme and prevents first-order ADAA's half-sample linear response from contaminating the harmonic branch. The transfer curve, drive factor, hybrid blend, asymmetry, knees, parameter IDs, presets, Q-Link mappings, latency and stage position remain unchanged. The compiled regression verifies dry-path transparency, residual DC rejection, headroom, finite recovery and independent L/R state.


## Sampler Taste — vintage sampler texture

Sampler Taste is an optional channel-local colour stage placed immediately before the permanent Valve stage. At 0% it returns the input sample unchanged and clears its own memory. Increasing the control progressively moves the converter model from 16-bit toward 12-bit quantization, applies a 14.5 kHz one-pole reconstruction shade, and adds a restrained asymmetric low-order transfer for body. A 4 Hz DC servo removes the offset from the even-harmonic component. The clean signal is blended with this model by the same smoothed amount, so the control is click-safe and its default is transparent. The intentional quantization texture is part of the effect; this stage is not claimed to recreate a specific AKAI model or to be bit-identical to period hardware. The filter coefficient is calculated in prepare(), with no allocation or per-sample transcendental calls. Stereo state is independent.


## Graphic EQ update — hybrid musical / proportional-Q response

The sixteen graphic bands now combine the broad, low-ripple behaviour desired for small tonal moves with proportional-Q focus for stronger corrections. Bandwidth remains at the broad endpoint through ±2 dB, then follows a smoothstep transition from 2 to 12 dB toward the existing per-band fractional-octave target. This keeps ±1–2 dB adjustments deliberately musical, progressively tightens the response around ±4–8 dB, and reaches the established focused width at ±12 dB. The law uses absolute gain, so boost and cut remain exactly symmetrical. The 16 centre frequencies, parameter IDs/order, gain range, per-band endpoint widths, RBJ coefficient equations, 64-frame coefficient cadence, 10 ms smoothing, and independent stereo filter states are unchanged.


## Serial channel-strip compressor

The Dynamics compressor is now fully serial: after the gate, the signal is multiplied directly by the compressor gain and makeup gain. The former parallel/New York dry-wet blend is removed from the signal path and from the Dynamics page. The historical `comp_mix` parameter slot remains registered but non-automatable and unused, preserving parameter indexing and serialized session compatibility; it no longer changes the audio.
