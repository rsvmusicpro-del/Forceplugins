## StrattTrack 1.9.60 — retire the Imager interface

- Remove the Imager page and all of its visible controls from the MPC/FORCE touch UI.
- Preserve historical parameter slots and indices internally so saved MPC projects, automation and the MPC Sample 3+3 mapping are not shifted or reinterpreted. These legacy slots are not presented as controls in the current UI.
- Keep the remaining Input, Filters, Pultec EQ, Graphic EQ, Dynamics, Colour and Output pages and their control order unchanged.
- Add contract assertions for the seven-page UI and absence of an Imager tab.

## StrattTrack 1.9.59 — fixed Sampler Taste latency and calibrated Tape poles

- Declare the Sampler Taste resampler's measured 62-sample group delay in the VST host metadata; keep the latency constant while the colour control is bypassed or automated.
- Keep the 62-sample dry compensation line running at 0% colour so the host's latency report remains truthful and wet/dry alignment does not change during automation.
- Design Tape's 110 Hz head-bump and 15.5 kHz head-loss one-pole coefficients from the exact digital -3 dB equation; bypass a corner outside the conservative 0.49 × Fs design region.
- Add executable latency and pole-response regressions. No parameter IDs/order, UID, presets or MPC Sample Q-Link assignments change.

## StrattTrack 1.9.58 — focused Colour workflow and output cleanup

- Remove True Peak and integrated Loudness readouts, their transient host parameters, DSP implementation, regression and project documentation. Keep the live Comp GR readout.
- Reorder Colour controls and row-based Q-Link groups to keep Drive/model/bass protection together, Sampler Taste/model together, then Tape and Velvet in the documented DSP sequence.
- Keep the existing audio processing order and all sound-shaping controls; preserve parameter IDs/order through Comp Detector, presets, UID and MPC Sample 3+3 hardware knob mapping.
- Update plugin/host version metadata to 1.9.58.

## StrattTrack 1.9.55 — selectable peak / RMS compressor detection

- Add a Peak/RMS detector selector to the Dynamics page; Peak remains the default so existing sessions and presets retain their previous compressor response.
- Run peak and stereo-linked power envelopes in parallel, then select the detector with a smoothed control. RMS uses the square root of the exponentially averaged max-channel power; a hard-panned source therefore keeps the same threshold calibration.
- Append one parameter only; preserve every existing parameter ID/index, saved preset value, automation lane and MPC Sample 3+3 Q-Link mapping.
- The RMS path uses bounded input samples, denormal-safe power state and the existing attack/release timing. No allocation, locks or per-sample logarithms are introduced.

## StrattTrack 1.9.54 — selectable Drive circuits and sampler voicings

- Add six Drive circuit families: Console (legacy transfer), Tube, Klon-style transparent blend, Mid OD with a 720 Hz–5.2 kHz pre/post focus, RAT-style harder saturation and Fuzz-style asymmetric saturation. These are original DSP curves inspired by circuit behaviour, not bit-exact hardware or commercial-plugin emulations.
- Extend the ADAA antiderivative and bounded Gauss-Legendre automation integrator to interpolate both Drive amount and circuit selection, preserving the existing anti-aliasing path and clean 0% identity. Add restrained profile-specific level compensation to reduce misleading loudness jumps while preserving headroom.
- Add Drive Bass protection: a 140 Hz one-pole split rejoins the low band cleanly while the selected circuit processes the high band. The control is continuous and zero-default.
- Add Classic, MPC60-inspired, SP-1200-inspired and S950-inspired Sampler Taste voicings with separate word-length and reconstruction-filter curves. These are musical approximations, not exact converter/sample-rate replicas.
- Append three parameters only; existing IDs, indices, saved programs, automation and MPC Sample 3+3 Q-Link mapping remain unchanged. The new parameters are available in the Colour page on the MPC full UI.
- Regression coverage checks each circuit's antiderivative, steady and automated ADAA paths, sampler-profile differences, finite output and exact bypass.

## StrattTrack 1.9.53 — professional RMS gate detector

- Replace peak-following gate decisions with a stereo-linked, squared-amplitude detector. The detector follows the louder channel, so a hard-panned source still opens both channels without a 3 dB threshold shift.
- Add a 1 ms detector attack and 5 ms detector release, independent from the user-controlled audible gate Attack/Release. Preserve the 3 dB amplitude hysteresis (6 dB in power), Hold, Range and existing parameter identities.
- Bound samples before squaring, flush denormal detector state, and keep the detector free of allocation, locks and per-sample transcendental calls.
- Add a calibration regression proving a sine that crosses the threshold at its peaks but remains below it in RMS does not open the gate.
- Power-domain detector: `p[n] = max(L[n]^2, R[n]^2)`; `e[n] = a e[n-1] + (1-a)p[n]`; `a = exp(-1/(tau Fs))`; open at `e > T^2`, close below `T^2 * 10^(-6/10)`. The -6 dB power hysteresis corresponds to 3 dB amplitude hysteresis.
- Existing Gate parameters, parameter indices, presets, Q-Link mappings, and audio-chain order remain unchanged.

## StrattTrack 1.9.52 — denormal-safe magnetic colour chain

- Flush denormal-sized values from Tape's magnetic-memory, playback-head and low-frequency head-bump recursive states, and from the stage output. This avoids ARM64 denormal slowdowns during quiet tails without changing normal-level tone or the control/parameter contract.
- Extend the Tape regression with a subnormal-input case and a state-recovery comparison against a freshly prepared instance.
- The existing Coloration order, parameter IDs/order, presets, Q-Link mappings, latency and all other stage transfers remain unchanged.
- Formula basis: `d = 1 + 3a`; `S(x) = x(27 + x²)/(27 + 9x²)`; one-pole state update `z[n] = z[n−1] + α(x[n] − z[n−1])`; states below `1e−30` are flushed to zero.

## StrattTrack 1.9.51 — magnetic Tape coloration

- Add a continuously variable Tape control on the Colour page, immediately after Sampler Taste and before the existing Valve stage.
- Model tape-style soft-knee compression/saturation with a unity-slope rational transfer, bounded magnetic-memory feedback, high-frequency head-loss shading and a restrained low-frequency head bump.
- Keep the new parameter appended after all existing parameters so prior automation, saved projects and parameter indices remain stable. The Tape stage is zero-default and state-reset safe.
- DSP is original MIT-licensed code; it does not copy proprietary UAD or Airwindows implementations.
- The dedicated Tape regression covers transparent bypass, level-dependent compression, magnetic-memory reset, malformed input and supported sample rates.

## StrattTrack 1.9.50 — EQ cleanup and host automation

- Remove the obsolete four-band EQ parameters and the unused `input` / `comp_mix` slots entirely.
- Rename the EQ pages to **Pultec EQ** and **Graphic EQ**; order Imager controls to follow the DSP stages.
- Keep every useful user control available to host automation; Comp GR remains read-only telemetry.
- Update MPC hardware knob indices to match the cleaned parameter list.

## StrattTrack 1.9.49 — lower-cost variable-Drive ADAA

Replace the five-point recursive quadrature used only while input and Drive move together with eight-point Gauss-Legendre integration and a bounded depth-two refinement. The worst-case evaluation budget falls from 310 to 112 transfer evaluations per channel for an input interval crossing zero, while the independent full-range automation reference remains within the existing 2e-6 absolute-error tolerance. Steady-drive transfer, controls, parameter IDs/order, presets, latency and UI remain unchanged.

## StrattTrack 1.9.48 — shared multiband width ceiling

The Low, Mid and High Imager bands use the same full-band covariance ceiling. Calculate the ceiling once per sample and reuse it for all three requested band widths, instead of evaluating the same double-precision square root three times. This removes two square roots per stereo frame from the Imager hot path while preserving the original sample-by-sample detector response, each band's independent width setting, and the exact covariance bound. No controls, parameter IDs/order, presets, Q-Link mappings, latency or filter responses change.


## StrattTrack 1.9.47 — Input pan and Console Fader order

The Input page now contains Preamp, Phase L/R, Invert L-R, Pan L/R and Console Fader, in that order. Console Fader is the final Input control. Pan L/R has moved out of the Imager page. The audio path now applies the dual-input pan matrix before the stereo Console7 stage, matching the page and intended gain staging. Parameter IDs/order, saved presets, automation identities and latency remain unchanged.

## StrattTrack 1.9.46 — joint multiband Imager safety

The Imager now measures Mid power, neutral-width Side power and the recombined three-band Side power. A shared, smoothed gain ceiling is applied after Low/Mid/High width shaping. It permits expansion up to the Mid-power boundary for normally correlated material, while Side-dominant material is not made less mono-compatible than its neutral-width baseline. The guard uses the actual recombined multiband signal, so different band-width settings cannot each spend the same full-band covariance allowance independently. It adds no controls, meters, latency, parameter IDs or parameter-order changes; power estimation is allocation-free and uses the existing 64-frame control cadence for its safety target.

## StrattTrack 1.9.45 — mono-compatible stereo doubler

The Imager page starts with a Stereo Doubler ON/OFF switch. For a one-channel host bus, the input is centred by duplicating the mono feed to L/R; on a stereo bus, the doubler engages only when the full-band input detector confirms balanced dual-mono material. A three-band parallel all-pass decorrelator generates a restrained Side component above a 140 Hz high-pass. The Side is encoded antisymmetrically (L = Mid + Side, R = Mid − Side), so the doubler's immediate mono fold-down is the original Mid at unity gain. The switch is smoothed over 10 ms on engage and 80 ms on release. Existing stereo programme is left unchanged by the doubler. StrattTrack remains a 2-input/2-output effect: the MPC host contract says an effect requiring more inputs than a track provides may be skipped on a mono-only track, so route a mono source to a stereo track when necessary for the host to supply a dual-mono bus. The effect adds no plugin latency and uses fixed biquad state with no audio-thread allocation or coefficient rebuild.

The doubler preserves the mono centre, not the perception of stereo width on a mono speaker. It can raise individual stereo-channel peaks because it adds a Side component; it does not apply automatic peak normalization or attenuate the Mid. Downstream non-linear processing and the existing Full Mono Compatibility mode can affect or intentionally remove the generated width.

## StrattTrack 1.9.44 — precise compressor and full-range Gain Reduction

The compressor now uses a ratio-independent 6 dB soft-knee reduction table plus a 0.05 dB linear-gain lookup, both built once during plugin construction, before the host can start the audio callback. Ratio automation only changes the reduction slope; it no longer rebuilds the curve, and the audio callback publishes only a linear-gain snapshot. The 30 Hz meter worker performs the dB conversion and host/UI notification off the real-time thread. The fourth-power overdrive grid and stereo-linked peak detector are retained. The Comp GR readout now covers 0–132 dB instead of silently saturating at 60 dB. Its parameter ID, index, non-automatable/transient contract and Dynamics-page position are unchanged. New runtime tests compare actual output RMS against an independent soft-knee calculation below, inside and above the knee, verify identical left/right gain reduction with asymmetric stereo input, and measure compressor attack/release directly in the audio path.

## StrattTrack 1.9.43 — finite-safe precision summing

The shared summing primitives now contain malformed automation and arithmetic at the float audio-bus boundary. Crossfades clamp invalid/out-of-range mix values to a safe normalized endpoint, preserve exact dry/wet endpoints, and sanitize non-finite inputs. Matrix products, Mid/Side decoding and mono fold-down retain double-precision accumulation and saturate only at the representable float limit, preventing an intermediate overflow from turning an otherwise recoverable audio path into infinity. Normal finite in-range processing is unchanged. Regression coverage includes cancellation, endpoint transparency, malformed mix values, NaN/Inf input and float-range overflow.
 
## StrattTrack 1.9.42 — zero-cost adaptive Clarity bypass

When Clarity is at its exact neutral setting, the adaptive 3.2 kHz detector and its two band-pass filters now stop processing and clear their recursive/envelope state. This removes needless per-sample detector work while the feature is bypassed and ensures re-engagement begins without stale gain reduction. The audio samples remain exactly unchanged at 0% Clarity. No parameter IDs/order, presets, Q-Link mappings, latency or active-stage transfer change. A compiled regression checks exact bypass, detector reset and clean re-engagement.

## StrattTrack 1.9.41 — stereo-linked adaptive Clarity

The Clarity stage now includes an adaptive 3.2 kHz band attenuator after the clean/driven tone blend. A linked peak detector uses the louder of the two channels, so both sides receive the same reduction and the stereo image does not wander when one channel has stronger presence energy. A 1.5 ms attack and 90 ms release preserve normal detail while restraining sustained or transient upper-mid buildup; maximum attenuation is bounded to 22%. At Clarity 0%, the stage leaves finite programme samples unchanged. Filter coefficients are prepared outside the audio callback, the detector is allocation-free, and no parameter IDs, order, presets, Q-Link mappings or latency change. This is a fixed adaptive tone refinement, not a user-adjustable dynamic-EQ band or a claim of mastering-grade de-essing.

## DSP validation — ADAA spectral regression matrix

The Drive/Circuit alias-rejection regression now sweeps 44.1, 48, 96 and 192 kHz, coherent tones spanning 466 Hz to 9 kHz, and three drive settings. Each case compares the static nonlinear transfer against the first-order ADAA output using non-harmonic FFT energy. The original 465.9 Hz / 0.8-drive reference retains its stricter 0.35 energy-ratio gate; the expanded matrix rejects non-finite results and gross regressions above 0.80. This is a regression screen, not a substitute for a high-rate oversampled reference or target-ARM profiling.

## StrattTrack 1.9.40 - live cutoff automation during Cleansweep order transitions

The outgoing HP/LP filter now follows cutoff automation throughout the 10 ms order crossfade. Coefficients are refreshed at the existing 64-frame control cadence while preserving the outgoing filter's recursive history, preventing the old branch from temporarily retaining a stale cutoff during simultaneous frequency/order automation. Initial unconfigured filters remain a neutral bypass. No parameter IDs, ranges, presets, Q-Link mappings, latency or steady-state filter responses change.

## StrattTrack 1.9.39 - sample-rate-aware graphic EQ

The 16-band graphic EQ now bypasses a band when its centre frequency is at or above 0.49 × Fs. Previously an unavailable high band was clamped down to the last representable frequency, potentially stacking several upper bands around 3.9 kHz in an 8 kHz session. Representable bands retain their original bell response. Bypass transitions clear the recursive state. No parameter IDs, band frequencies, presets, Q-Link mappings or latency change.

## StrattTrack 1.9.38 - sample-rate-aware EQ and colour voicing

The Pultec HF boost/attenuation, Warmth high shelf, Valve top shading and Velvet top shading now bypass when their selected/nominal corner is above the 0.49 × Fs design margin. Previously those controls could be clamped into the audible band at low sample rates, causing a selected 10-20 kHz setting to alter the 3-4 kHz region. Representable high-frequency choices retain their existing response. This also keeps low-rate presets from becoming unexpectedly dark or resonant. No parameter, preset, Q-Link mapping or latency change.

## StrattTrack 1.9.37 - transparent near-Nyquist low-pass behavior

The HP/LP page no longer clamps a requested low-pass corner above 0.49 times sample rate down to a lower cutoff. That clamp silently darkened the default 22 kHz LP at 44.1 kHz (moving it to 19.845 kHz) and at 48 kHz (21.6 kHz). Such near-Nyquist LP requests now bypass transparently; representable corners remain active with their intended Butterworth response. The same rule applies to the optional 1st-6th-order Cleansweep LP. Filter state is cleared on bypass transitions, preventing stale recursive memory from leaking when the filter is re-enabled. HP behavior and all user controls, parameter IDs, presets, mappings and latency are unchanged.

## StrattTrack 1.9.36 — transparent input DC conditioning

The Input page now removes subsonic DC offset with a 2 Hz first-order blocker before Preamp, polarity and Console7. This prevents converter/input DC from being amplified and driven into the nonlinear console stage. The blocker is per-channel, double-precision internally, sample-rate aware, denormal-safe and transparent within 0.1 dB at 20 Hz. No new parameter, latency, preset change or host mapping is introduced.

## StrattTrack 1.9.35 — near-mono covariance-safe Width expansion

The Width ceiling now bounds every nonzero Side-energy window, including Side power below the detector floor. Previously, a near-mono but still active signal could take the low-Side early return and allow a 200% expansion to turn a small positive covariance negative. Exact zero Side remains safe at any Width; truly silent stereo windows retain their existing neutral behavior. The change adds no DSP work, parameters, latency, preset/state changes or Q-Link changes. A numerical regression checks the sub-floor Side case against the covariance inequality.

## StrattTrack 1.9.34 — one-sided covariance-safe Width expansion

The broadband Width guard now distinguishes a genuinely silent stereo window from a one-sided programme. Previously, if either channel's smoothed power fell below the activity floor, the guard returned the requested width unchanged. With one silent channel and one active channel, a 200% M/S expansion could therefore change zero L/R covariance into negative covariance. The guard now bypasses its covariance calculation only when both channel powers are below the floor; otherwise it uses the full double-precision Mid/Side power relationship to cap expansion. Truly silent windows, narrowing, neutral Width, all controls, presets, saved state and Q-Link assignments remain unchanged. No new audio-thread work or parameters are added.

## StrattTrack 1.9.33 — full-band covariance guard for Width

The Width ceiling now uses a dedicated 50 ms covariance estimator on the complete post-Bass-Mono L/R signal, matching the spectrum to which Width is applied. The separate high-passed correlation detector remains unchanged, so low-frequency anti-phase content does not unnecessarily narrow healthy upper-band width. This closes a cross-band gap where correlated upper content could authorize expansion that worsened residual low-frequency anti-correlation. Expansion is held at unity until valid broadband detector energy is available; narrowing and 100% Width remain immediate. No new parameters, allocation, latency, preset/state changes or Q-Link changes are introduced.

## StrattTrack 1.9.32 — block-rate Cleansweep parameter snapshots

The HP/LP enable switches are now read once per 64-frame DSP control chunk and reused by the sample loop. This removes two atomic parameter reads per audio sample while preserving the existing 10 ms enable smoothing, filter transfer, automation response to within one internal chunk, parameter IDs/order, presets, saved-state compatibility, latency and audio output. No filter coefficients or sound-shaping curves change.

## StrattTrack 1.9.31 — transparent hybrid-triode Valve voicing

The fixed Valve stage now subtracts the matching first-order ADAA identity midpoint and applies its 3 Hz DC servo and 18 kHz HF shading to the nonlinear harmonic residual only. The original programme path is no longer passed through the DC blocker, preventing low-frequency gain/phase loss while retaining the existing 72/28 warm/sharp voicing balance, hybrid ECC83/6SN7 curve, harmonic character and host-state compatibility. A compiled C++ regression covers exact zero-residual transparency, DC rejection, headroom, malformed-sample recovery and independent stereo histories.


## StrattTrack 1.9.30 — residual-only Velvet coloration

Velvet now filters and blends only the nonlinear saturation residual, not a low-passed copy of the entire programme. Its residual calculation also subtracts the matching first-order ADAA identity midpoint, preventing the antialiasing integrator's half-sample response from changing the clean signal. This preserves the clean signal's small-signal gain and phase response while retaining the 3 Hz residual DC servo, 13.5 kHz harmonic shading, independent stereo state, ADAA, smooth 0–100% control and exact 0% bypass. Parameter IDs/order, presets, Q-Link mappings, latency and the Coloration page remain unchanged.


## StrattTrack 1.9.29 — Velvet warm-shaded coloration

Adds an independent **Velvet** control to the Coloration page. Its allocation-free, antiderivative-antialiased rational saturation adds restrained even harmonics; a DC servo removes the generated offset, and a 13.5 kHz one-pole softens the upper edge in a parallel blend. The amount is smoothed, stereo channels keep independent filter/DC memories, and 0% is an exact bypass. The effect is inspired by the subtlety, tone-colour and saturation families represented in Airwindows Collections; it is an original StrattTrack DSP design, not copied Airwindows code. The new parameter is appended after all existing IDs, defaults to 0, and is appended as neutral to both factory programs.

## StrattTrack 1.9.28 — cached Coloration coefficient design

Warmth and Clarity retain their existing RBJ shelf/bell curves, smoothing, parallel placement and per-channel recursive histories. Their coefficients are now rebuilt only when the smoothed control values actually change, rather than recalculating the same trigonometric designs on every 64-frame block after the controls settle. The cache is invalidated on reset/prepare and both clean and driven paths are updated together, so automation, presets, sample-rate changes and channel independence retain their existing behaviour. No parameter IDs/order, ranges, precision, defaults, presets, Q-Link mappings, latency or audio transfer are changed.

## StrattTrack 1.9.27 — Pultec low-frequency interaction calibration

The EQP-1A low-frequency boost/attenuation interaction contour is now centred one decade above the selected 20/30/60/100 CPS turnover, matching Pulse Techniques' published description of the signature lift-and-dip response. The separate low-shelf turnovers retain their measured half-octave offset (attenuation at √2 × the boost corner); the contour depth law, high-boost sharp/broad gain relationship, high-attenuation shelf, all parameter IDs/ranges/precision, presets, Q-Link mappings, latency and signal order are unchanged. Independent frequency-response regressions cover the LF contour centre, exact one-pole shelf corners, HF resonant peak and HF attenuation endpoints across supported sample rates. This remains a curve-fitted digital emulation, not a component-by-component circuit simulation or a claim of bit-exact UAD identity.

## StrattTrack 1.9.26 — covariance-bounded stereo width

The Width control retains its Mid/Side matrix, so the mono fold-down reference (Mid) remains unchanged. For expansion above 100%, a block-rate ceiling is derived from the measured high-passed L/R covariance: widening cannot create negative output cross-covariance from a non-negative starting point; already negative covariance is not made worse because expansion is capped to unity. Positively correlated material can still widen up to the covariance limit; neutral or anti-correlated material is not pushed further toward phase opposition. Narrowing and 100% width remain unchanged. The correlation detector continues updating sample-by-sample; only the square-root ceiling is evaluated once per 64-frame chunk. No parameter IDs/order, defaults, presets, Q-Link mappings, latency or saved-state layout change. Compiled regressions cover positive, zero and negative correlation, unequal channel powers, quiet/invalid detector windows and the covariance inequality.

## StrattTrack 1.9.25 — asymmetric Drive harmonics

Drive/Circuit now adds a restrained, Drive-scaled even-harmonic component to its existing rational soft-saturation curve. The asymmetry is zero at Drive=0 and rises smoothly to 5.5% at full Drive, adding a subtle second-harmonic character without changing the existing control layout, parameter IDs, automation range, presets, or signal order. The ADAA antiderivative now includes the exact integral of the squared saturation branch; a cancellation-safe small-signal series and the existing adaptive input/Drive trajectory integration keep the new component antialiased under fast automation. The downstream 3 Hz DC servo removes the asymmetric transfer's DC component. Independent numerical tests compare the transfer and integrated output against high-resolution Simpson references.

## StrattTrack 1.9.24 — finite-safe host output boundary

A final finite-value guard now protects every host output channel, including mono fold-down, after the master gain. Finite programme samples pass through unchanged; NaN and positive/negative infinity are replaced with silence rather than being sent to the MPC host. This is a last-resort bus boundary and does not alter normal gain staging or the internal DSP signal flow. Regression tests cover finite values and all non-finite float classes.

## StrattTrack 1.9.23 — finite-safe M/S sample boundary

The shared M/S matrix now contains non-finite channel samples locally (invalid samples become silence), treats a non-finite Side gain as transparent unity, and bounds the Side gain to the Imager's supported 0–200% range. Double-precision matrix arithmetic remains in place and the final float conversion is bounded to the representable float range. Valid in-range programme material is unchanged. Regression coverage includes NaN/Inf in either channel, invalid gain, and the maximum supported Width.

## StrattTrack 1.9.22 — bounded mono-side gain recovery

The shared M/S safety-gain smoother now validates its state, target and attack/release coefficients before interpolation. Invalid state or target values fail toward neutral unity, invalid coefficients hold the current safe gain, and the result is constrained to [0, 1]. This prevents malformed detector state from propagating NaN, overshoot or unintended Side polarity into the output. Valid finite in-range operation is mathematically unchanged; the general Width control remains independent and may still widen Side above unity.

## StrattTrack 1.9.22 — strict correlation power-domain validation

The shared normalized-correlation helper now rejects negative mean-square inputs and negative activity floors before evaluating the denominator. This enforces the physical domain of RMS power, while preserving the existing double-precision denominator, quiet-window behaviour, coefficient clamp, detector timing, all ordinary valid signal results, parameters, presets and routing.

## StrattTrack 1.9.20 — robust shared mono-correlation estimator

The Auto Mono Compatibility detector now uses the same normalized-correlation helper as the general Correlation control. This keeps both estimators on one guarded double-precision denominator path, avoids float-product overflow for large finite channel powers, clamps the coefficient to its physical [-1, +1] range, and returns a neutral value for invalid or below-floor windows. The activity threshold, 20 ms detector window, protection curve, smoothing, audio routing, parameter IDs/order, presets and UI are unchanged.

# StrattTrack 1.9.21

## 1.9.18 UAD Pultec control naming

Renamed the Pultec EQ labels to match Universal Audio's documented EQP-1A terminology: Low Frequency, LF Boost, LF Attenuation, High Frequency, HF Boost, HF Bandwidth (Q), HF Attenuation Frequency and HF Attenuation. This is a display-label and version update only; parameter IDs, DSP processing, parameter order, ranges, defaults, presets, saved-state compatibility and Q-Link assignments are unchanged.

## 1.9.16 Dynamics Q-Link grouping

The Dynamics page now keeps the Gate and Compressor controls in separate horizontal Q-Link groups: four primary Gate controls, Gate Release on its own centered group, four Compressor timing/threshold controls, then Comp Mix, the read-only Comp GR display and Comp Makeup. This removes the previous mixed Gate/Compressor Q-Link row. The Comp GR readout remains non-automatable and receives no Q-Link assignment. This is a UI/layout refinement only; audio processing, parameter identities/order, ranges, defaults, presets, saved-state compatibility, signal path and MPC Sample knob assignments are unchanged.

## 1.9.15 shared Full Mono gain computation

Full-mode Side attenuation now calculates its square-root split once per sample and reuses the same value at the Imager and final post-Out-Pan guard. This removes one repeated square-root operation from the Full-mode audio path without changing the Side-gain transfer, smoothing, Mid level, parameters, presets, latency or saved-state contract.

## 1.9.14 Full Mono protection after output balance

Full Mono Compatibility now constrains the Side component after Out Pan as well as at the Imager and post-colour boundary. A left/right output-balance move can otherwise recreate a Side component after the previous mono guard, contradicting the Full-mode dual-mono contract. The final guard reuses the existing smoothed mono-safety gain and detector; it adds no parameter, detector, latency or audio-thread allocation. Off and Auto output balance are unchanged.

## 1.9.7 bounded Drive automation cost
The Drive/Circuit ADAA path keeps its existing rational transfer and input/Drive trajectory integration, but caps adaptive Gauss–Legendre refinement at three levels. The worst-case quadrature budget falls from 2,550 to 310 transfer evaluations per channel for a zero-crossing interval. The compiled regression continues to compare the full-range automation sweep against an independent high-resolution Simpson reference (2e-6 absolute tolerance). No parameter IDs/order, ranges, defaults, presets, Q-Link mappings, latency or steady-state transfer are changed.

## 1.9.8 eight-page control layout and DSP path

The interface is organized into eight pages: **Input**, **Imager**, **Filters**, **Pultec EQ**, **Graphic EQ**, **Dynamics**, **Colour** and **Output**. HP/LP and both Cleansweep filters are isolated on Filters; the Pultec EQ and 16-band Graphic EQ each have a dedicated page. Imager controls follow the stereo-processing sequence, beginning with Stereo Doubler before Rotation, then Bass Mono, correlation protection, width shaping and centre/depth.

The active DSP order is: Preamp → Phase L / Phase R → Invert L-R → Input Pan L / Pan R → Console Fader → Stereo Doubler → Rotation → Bass Mono → Correlation → Mono Compatibility / Mono Threshold → Width → Low/Mid/High Width → Center / Depth → HP / LP → Cleansweep → Pultec EQ → Graphic EQ → Gate → Compressor → Drive → Warmth → Clarity → Circuit Mix → Out Pan → Output. The Auto mono-protection decision acts in the Imager before width shaping. Full mode additionally reuses that same smoothed Side-gain decision as a strict dual-mono output invariant; it does not create a second detector. The fixed ADAA valve voicing is implemented internally as the final substage of Circuit Mix.

## 1.9.5 frequency-aware mono-compatible width control
The Correlation safeguard now measures normalized L/R correlation above the Bass Mono crossover rather than allowing anti-phase sub/bass energy to narrow the entire stereo image. Bass Mono independently reduces low-frequency Side, while the Correlation control protects upper-band width only when that band itself becomes anti-correlated. Its detector has a finite-safe, normalized coefficient with a defined low-level activity floor. The M/S output matrix still leaves Mid untouched, preserving the mono fold-down; smoothing, control range, parameter identities/order, presets, Q-Link mappings, latency and saved-state layout are unchanged.

## 1.9.4 musical negative-correlation control
The IMAGER-page Correlation control now uses a smooth soft knee: mild negative correlation (down to rho = -0.15) leaves stereo width untouched, then Side reduction increases smoothly to the selected depth by rho = -0.90. This avoids over-narrowing naturally wide material with only modest phase differences while retaining strong protection for severe anti-phase content. The Side-gain target uses an 8 ms engagement and 120 ms recovery to prevent width flutter around the knee. Mid is unchanged, so mono fold-down level remains invariant. The Imager Mono Compatibility Auto/Full stage keeps its existing 20 ms detector, 5 ms engagement and 100 ms recovery. No parameter IDs/order, ranges, defaults, presets, Q-Link mappings, latency or saved-state layout change.

## 1.9.3 neutral biquad CPU bypass
All RBJ biquads now detect an exact unity transfer after coefficient quantization. A neutral section clears its old recursive state and bypasses the per-sample recurrence; the next non-neutral design reactivates processing. This particularly reduces work at default settings, where the 16 graphic-EQ bands and several tone/Pultec sections are flat, while preserving the existing smoothing, coefficient stability checks, audible transfer, parameters, presets and latency. Non-finite samples still fail closed and denormal inputs remain flushed.

## 1.9.2 precision stereo compatibility matrix
The Imager Mono Compatibility M/S reconstruction calculates Mid and Side products in double precision before returning to the float audio bus. This reduces avoidable rounding and cancellation for near-identical or near-opposite channel material. The stage acts once, after Bass Mono and Correlation and before Width; its mode/threshold behaviour, 5 ms engage and 100 ms release, parameters, presets and host mappings are preserved.
The dedicated C++11 regression compares the final matrix against a double-precision reference for adjacent float samples across 41 signal exponents; it also retains the Off/Auto/Full, Mid-invariance and smoothing checks. This is a focused numerical test, not a substitute for the full native/ARM build and host-simulator validation.

## 1.9.1 precision summing for stereo and parallel paths
The stereo input-pan matrix, M/S reconstruction, serial filter-order/wet blends, parallel compressor and Drive/Circuit blends, and mono fold-down now use double-precision products/accumulation before returning to the 32-bit audio bus. This reduces rounding error and cancellation loss at summing points while retaining the MPC/VST float interface, existing signal flow, mix laws, gain staging, parameters, presets and latency. No oversampling or hidden gain compensation is introduced; mix endpoints remain exact.

# StrattTrack 1.9.0

## 1.9.0 faster final mono-compatibility response
The Imager Mono Compatibility stage now uses its own 20 ms normalized-correlation estimator, while the general Correlation control retains its established 50 ms response. This reduces the time required to detect a newly anti-correlated stereo image without changing the general stereo-width safeguard. The Imager Side reduction still engages over 5 ms and restores width over 100 ms; Mid remains unchanged. No parameter, preset, Q-Link mapping, latency or saved-state change is introduced.

# StrattTrack 1.8.9

## 1.8.9 full host-block processing and tail metadata
The audio callback now processes every frame supplied by the host, including blocks up to the 4,096-frame size exercised by the host simulator. Internal DSP/control refresh remains bounded to 64-frame chunks. The VST tail declaration is changed from “no tail” to “unknown”, because the channel strip contains recursive filters and stateful dynamics/colour stages. Existing parameter IDs/order, presets, mappings, signal flow and latency remain unchanged.


## MPC OS compatibility

StrattTrack is a native **VST2 effect for standalone MPC OS**, not a desktop Windows/macOS VST. The supported installation target is MPC OS 3.10.1 or later with **Enable Enhancements** and **External Plugin Support** enabled. The build produces both `arm32` and `arm64` binaries for the corresponding MPC hardware families. As an effect, it also supports MPC Sample firmware 1.4.0 or later as a Knob FX; its six hardware controls are mapped to Output, HP Freq, LP Freq, Preamp, Drive and Circuit Mix in `plugin.json`.

The host contract is stereo, non-interleaved 32-bit float, in-place processing at 44.1 kHz. The CI and host simulator now exercise every documented MPC OS callback size (32, 64, 96, 128, 192, 256 and 512 frames), plus larger blocks as defensive stress cases. The build validator checks both ARM ELF architectures, VST2 entry point, GLIBC requirements, plugin identity/UID, folder naming, skin parameter references, Q-Link mappings and `version.xml` UI compatibility. A simulator pass is not a substitute for testing on each physical MPC family; no physical-device validation is claimed here.

## 1.8.8 stereo control precision

Pan L/R, Out Pan, Width, Correlation and Mono Threshold now expose three-decimal readouts; Bass Mono frequency exposes 0.1 Hz readout precision. All controls retain their existing continuous normalized host mapping, ranges, defaults, smoothing and DSP transfer. Parameter IDs/order, presets and saved-state compatibility are unchanged.

## 1.8.7 fine-grained control readouts

Extends two-decimal value readouts across continuous gain, dynamics, pan, mix, width, tone and timing controls. Console Fader retains four decimal places and the 16 graphic-EQ faders retain 0.01 dB display resolution. The MPC host continues to send normalized floating-point parameter values; this improves displayed precision without quantizing input or changing parameter ranges/defaults, parameter IDs/order, presets, DSP transfer or automation mapping.

## 1.8.6 precision faders and parameter readout

Promotes Console Fader to a dedicated unipolar horizontal film-strip fader with its precision knob overlay. All sixteen graphic-EQ faders retain continuous bipolar control and expose the precision knob overlay; their displayed gain resolution is increased from 0.1 dB to 0.01 dB. Console Fader readout precision increases from three to four decimal places. Parameter IDs, order, ranges, defaults, presets, DSP transfer and host mappings are unchanged.

## 1.8.5 gate hold and parallel compression

Adds an adjustable 0–250 ms Gate Hold (40 ms default) after the independent fast detector and 3 dB hysteresis, preventing short gaps and transient dips from prematurely closing the gate. Adds a 0–100% Comp Mix (100% default) for parallel/New-York compression; the gate remains active on both paths and the compressor-only GR meter remains unchanged. Both controls are appended after all existing parameters, preserving every historical ID/index, preset value, UID and MPC Sample knob assignment. The real-time path uses bounded sample-count state and smoothed linear blending.

## 1.8.4 compressor and gate dynamics refinement

The compressor uses a 6 dB soft knee with a quartic-grid gain table, preserving the 1:1 transparent setting and the selected ratio above the knee without per-sample logarithms or exponentials. The gate uses a fast independent hysteretic detector and applies its user Attack time to opening and Release time to closing.

## 1.8.3 graphic-EQ upper-band frequency accuracy
The 16-band graphic EQ now keeps the nominal 20 kHz centre active at 44.1 kHz. Previously the availability check allowed it (up to 0.49 × sample rate) while the coefficient design silently clamped it to 0.45 × sample rate, shifting the band to 19.845 kHz. The EQ bandwidth/Q design and peaking biquad now share the 0.49 × sample-rate design boundary; Nyquist-limited bandwidth and the existing post-quantization Jury stability guard remain in force. Parameter IDs, ranges, presets, latency and the other EQ topologies are unchanged. The regression checks the actual 20 kHz centre and peak response at 44.1 kHz.

## 1.8.2 precision-matched Pultec shelf corners
The Pultec low-boost, low-attenuation and high-attenuation split filters now use an exact digital one-pole -3 dB corner instead of the exponential analog-frequency approximation. The difference is negligible in the low band but materially corrects the 5/10/20 kHz attenuation controls near Nyquist (for example, the old 10 kHz pole at 44.1 kHz landed near 12.43 kHz). The requested corner is safely limited to 0.45 × sample rate. All 71 parameter identities, control ranges, preset state, filter topology, latency and realtime processing constraints are preserved. Independent regression checks verify the -3 dB corner across all Pultec frequency choices and host rates from 8 to 384 kHz.

## 1.8.1 warm valve voicing
## 1.8.1 warm valve voicing
The permanent hybrid triode stage keeps its existing transfer topology, analytic antiderivative, first-order ADAA, short-interval Gauss-Legendre fallback, DC blocker, sample guards and real-time state layout. The ECC83/12AX7 and 6SN7 blend is gently re-voiced for slightly stronger even-harmonic warmth while retaining unity small-signal fundamental gain. No parameter, UI mapping, latency, oversampling, allocation or per-sample transcendental operation is added. Independent valve regression checks cover the primitive/transfer relationship, ADAA against quadrature, short intervals at every knee, and the second-harmonic/level-neutrality target. This is a controlled DSP voicing change, not a claim of measured hardware emulation.

## 1.8.0 adaptive Drive/Circuit ADAA
Drive automation now uses error-controlled five-point Gauss–Legendre integration, reusing interval estimates during recursive subdivision and splitting at input zero crossings. This avoids the previous fixed, amplitude-dependent subdivision cost on ordinary automation while retaining a bounded worst-case path for full-scale transients. The rational transfer, analytic steady-state ADAA, parameter IDs/order, clean bypass and real-time signal path are preserved. A deterministic full-range regression sweep compares the adaptive result against an independent high-resolution Simpson reference.

## 1.7.8 recursive DSP denormal hardening
Flush sub-threshold recursive state and outputs in the shared Butterworth filters, variable-order Cleansweep cascade, Circuit ADAA history and permanent valve/DC path. Values below 1e-30 are set to exact zero only after finite-value validation; normal programme material, filter coefficients, latency and control behaviour are unchanged. A compiled impulse-tail regression checks exact-silence recovery for the shared and StrattTrack filter paths. The Airwindows Console7 stage already had its own denormal protection.

## 1.7.7 denormal-safe recursive filter state
The StrattTrack biquad bank now flushes recursive delay values and outputs below 1e-30 to exact zero after finite-value validation. This prevents extremely quiet filter tails from entering IEEE-754 subnormal arithmetic on ARM processors. The threshold is over 150 dB below normalized full scale, so normal audible signal and filter coefficients are unchanged. A standalone numerical regression covers positive/negative subnormals, threshold boundaries, ordinary small signals, NaN and infinity; the plugin integration is also checked by the StrattTrack contract suite.

## 1.7.6 double-precision tone-filter design
RBJ shelf and resonant-boost coefficient design now retain double-precision trigonometric and gain intermediates until the existing validated float-coefficient storage boundary. This reduces avoidable rounding in the Pultec resonant boost and tone shelves near the supported Nyquist limit without changing parameter ranges, topology, latency or neutral settings. Regression checks cover endpoint/centre response and pole stability from 8 to 384 kHz.

## 1.7.5 Cleansweep order automation correction
Rapid HP/LP order changes no longer restart an active old/new filter crossfade. The latest requested slope is queued until the current 10 ms one-pole transition settles, preventing the old filter path from being discarded mid-fade.

## 1.7.5 regression coverage
The runtime suite exercises rapid retargeting of both the serial HP and LP order controls while a 10 ms one-pole crossfade is active. It verifies that the active old/new filter pair remains unchanged, that the latest queued order is applied at the transition boundary, and that the retargeted render matches a reference instance.

## 1.7.4 host-block smoothing correction
Dynamics thresholds, range, ratio, makeup and Drive, along with the Pultec control bank, now advance in bounded 64-frame chunks rather than one update per host callback. Large callback sizes can no longer collapse the intended 10 ms glide into a near-instantaneous jump; the new runtime regression compares compressor-makeup automation at 32-, 128- and 512-frame host blocks.

Stratt SSL-style stereo channel strip for Akai MPC / Force external effect hosting.

## 1.3.1 stability update
The permanent hybrid triode stage now fails closed on non-finite upstream samples, clears its per-channel ADAA/DC memory after a corrupted sample, and bounds its input to ±64 before evaluating the antiderivative; this prevents a single invalid or extreme sample from contaminating subsequent audio. The new independent numerical regression suite differentiates the hybrid antiderivative, compares ADAA divided differences against split Gauss–Legendre integration across both valve knees, and checks short-interval stability.

## Real-time compressor gain reduction

The DYNAMICS page includes a live `Comp GR` numeric readout in dB, placed between Comp Release and Comp Makeup. It reports the positive magnitude of the linked compressor's gain reduction (0.0–132.0 dB), measured in the audio callback and published to the host UI asynchronously at approximately 30 Hz; 0.0 dB means no compression. It is a non-automatable, transient telemetry parameter (not stored as project state) and excludes gate attenuation and makeup gain, so it reports the compressor stage itself without changing the audio path or existing parameter identities.

## Warmth and Clarity tone shaping

The IMAGER page adds two independent, neutral-by-default tone controls after the 16-band graphic EQ and before linked dynamics: **Warmth** blends a broad +1.5 dB low shelf at 180 Hz with a gentle −1.25 dB high shelf at 10 kHz; **Clarity** blends a −1.5 dB low-mid bell at 280 Hz (Q 0.75) with a +1.75 dB presence bell at 3.2 kHz (Q 0.80). Both controls span 0–100%, glide over the existing 10 ms control interval and refresh stable biquad coefficients at the existing 64-frame cadence. At 0% both paths are exactly neutral; moderate settings are intended as subtle starting points, not automatic mastering. The contour is an original clean-room EQ design, not a model of a named console or proprietary plugin.

## Signal path
Preamp → Phase L/R → Invert L-R → Console Fader → Pan L/R → Stereo Doubler → Rotation → Bass Mono → Correlation → Mono Compatibility / Mono Threshold → Width → HP/LP → Cleansweep → Pultec → 16-band Graphic EQ → Gate → Compressor → Drive → Warmth → Clarity → Circuit Mix → Out Pan → Output. The fixed ADAA valve voicing is retained internally as the final substage of Circuit Mix, not as a separate processor after Circuit Mix.

The Drive/Circuit colour path now uses antiderivative antialiasing (ADAA) while preserving its rational transfer curve and exact 0% mix bypass. The dedicated PULTEC page exposes the EQP-1A controls: 20/30/60/100 Hz low boost and attenuation, 3/4/5/8/10/12/16 kHz high peak boost with sharp-to-broad bandwidth, and 5/10/20 kHz high shelving attenuation. The stage sits after HP/LP and before the 16-band graphic EQ. Control ranges follow Pulse Techniques' published specifications.

## DSP model and limits

At the exact 8 kHz lower processing boundary, Console7 designs its input filter for the actual host rate. Graphic-EQ bands whose nominal centres exceed 0.49 × sample rate are retained in saved parameter state but bypassed in audio, rather than being collapsed onto a shared near-Nyquist frequency.
The Pultec stage combines first-order low shelves, the measured higher attenuation turnover, a bandwidth-controlled RBJ peak section whose peak gain follows the measured sharp-versus-broad difference, a high-frequency attenuation shelf, and a broad low-frequency boost/attenuation interaction contour. The interaction term is a fitted digital approximation guided by Pulse Techniques' published EQP-1A specifications and Audio Precision response plots for the EQP-1A3. Pulse Techniques states that EQP-1A and EQP-1A3 use the same components and specifications. This is a curve-informed model, not a component-by-component passive-network simulation or a claim of bit-exact hardware identity: public curves are plotted sweeps rather than downloadable raw complex transfer data, so every intermediate knob position cannot be recovered exactly.

The 16-band graphic EQ uses stereo-linked RBJ peaking biquads at fixed logarithmic centres from 20 Hz to 20 kHz, with ±12 dB per band and gain-adaptive octave bandwidth: a smoothstep focus law moves from a broad 1.9-octave response toward each band's measured centre-spacing bandwidth as the slider approaches ±12 dB; the RBJ bilinear-transform bandwidth relation converts that octave width to a sample-rate- and centre-frequency-correct Q, including Nyquist headroom limiting. Boost/cut are symmetric, 0 dB is exactly unity, gain is smoothed over 10 ms and coefficients refresh every 64 frames; HP/LP are the shared second-order Butterworth sections used identically by StrattPultek and StrattTrack, with Q=0.7071, HP 20–1000 Hz, LP 1–22 kHz, a 10 ms logarithmic cutoff glide and 64-frame coefficient refresh. The 16 graphic-EQ gain smoothers and coefficients update at bounded 64-frame intervals, avoiding host-block-sized automation steps. Output master trim, Preamp, circuit mix, input pan, polarity, Pultec controls, graphic EQ gains, gate/compressor thresholds and ratios, makeup and circuit drive glide over a 10 ms control interval to reduce parameter-step artefacts. Dynamics values are smoothed in dB space before conversion to linear gain; the ratio-independent 6 dB soft-knee reduction curve is prepared outside the audio callback, then combined with a 0.05 dB linear-gain lookup. Ratio automation only changes the reduction slope; it does not rebuild tables or invoke logarithms/powers per sample. The fourth-power grid covers 0.5×–8,388,608× overdrive. Gate and compressor use independent linked-stereo peak envelopes and 3 dB gate hysteresis. Circuit Mix at 0% bypasses the user-controlled parallel Drive/Circuit colour path; its legacy low-level ADAA valve voicing remains active internally to preserve the established sound. No allocation, locks or I/O occur in the audio callback.

## UI and visual identity
StrattTrack follows the shared StrattPultek visual standard and repository MPC red UI kit, reflecting the native AKAI-inspired palette: charcoal background (#1E1D1E), dark-blue control accent (#123B70), white primary text and muted grey secondary labels. It uses the shared controls from `ui-kit/mpc-red` (knobs, faders, buttons, segments and toggles) and the matching 1280×628 panel background. The same visual treatment is applied consistently to eight pages: Input (Preamp, Phase L/R, Invert L-R, Pan L/R, Console Fader), Imager (Stereo Doubler, Rotation, Bass Mono, Correlation, Mono Compatibility/Threshold, Width, band widths, Center, Depth), Filters (HP/LP and Cleansweep), Pultec EQ, Graphic EQ (sixteen bands), Dynamics (Gate and Compressor), Colour (Drive, Warmth, Clarity, Circuit Mix) and Output (Out Pan and Output). Only presentation is shared; StrattTrack retains its own controls, signal path and DSP.

## Build and test
```sh
python tools/build.py plugins/StrattTrack
python tools/validate.py plugins/StrattTrack
python tools/package.py plugins/StrattTrack
```

The GitHub Actions workflow builds native, ARM32 and ARM64, validates the deployable folder, and exercises the host simulator at multiple sample rates and block sizes.


## Console emulation

The input Console stage is an attributed MIT-licensed adaptation of Airwindows Console7Channel, using its reference Fader law and channel transfer with polynomial ADAA for lower aliasing on MPC ARM hardware. It is not bit-identical to the original VST, and it does not claim to reproduce the separate Console buss summing/decode stage. See `DSP-NOTES.md`.


## Stereo field controls (1.1.5)

Width uses M=(L+R)/2, S=(L−R)/2 and reconstructs L=M+wS, R=M−wS: 100% is transparent, 0% is mono, and 200% doubles existing Side energy without manufacturing stereo from mono. Correlation is an adaptive safeguard, not a correlation meter or automatic phase-alignment claim: it estimates normalized L/R correlation over a 50 ms one-pole window and attenuates Side only in proportion to negative correlation. At 0% it is transparent. Bass Mono removes the low-passed Side component using a smoothed one-pole cutoff (20–400 Hz), retaining the Mid/mono bass. Invert L-R smoothly exchanges channel positions; Phase L/R remain independent polarity switches. These tools reduce common compatibility risks but cannot guarantee mono compatibility for every source; audition the mono sum.


## Mono-invariant channel exchange (1.1.9)

The M/S Side inversion coefficient is calculated once per host block rather than evaluating cosine per sample, keeping the audio loop free of per-sample trigonometric coefficient work.

Invert L-R now performs its transition in the M/S domain: Mid remains exactly unchanged while Side is multiplied by cos(πt), t∈[0,1]. At the endpoints this is transparent or a true L/R exchange; during the transition a dual-mono signal retains unity gain instead of receiving the +3 dB midpoint bump caused by an equal-power crossfade.

## Click-safe polarity switching (1.1.8)

The per-channel zero-crossing detector now explicitly seeds its previous-sample history before accepting a crossing; a polarity toggle immediately after reset can no longer mistake the initial zero-valued history for a real crossing and invert at an arbitrary non-zero sample. The existing bounded 20 ms timeout and 1 ms fallback remain unchanged.

Phase L/R are discrete polarity inversions, not continuous phase rotation. A switch commits at the next channel-specific zero crossing; DC or near-DC content uses a bounded 20 ms wait followed by a 1 ms one-pole transition. This avoids the long amplitude dip caused by linearly smoothing a polarity multiplier from +1 to -1.


## Serial Cleansweep stage (1.2.2)

A second, independent HP/LP bank follows the original channel HP/LP pair and precedes the Pultec and 16-band graphic EQ. Both filters have independent enable, logarithmically smoothed cutoff and 1st–6th-order Butterworth slope. Order changes use a 10 ms one-pole old/new filter crossfade; if another order request arrives before it settles, the latest requested order is queued until the active transition completes, avoiding an abrupt loss of the old filter path. The 1st-order setting is the gentle 6 dB/octave Butterworth baseline of bx_cleansweep Pro; higher orders use bilinear-transform Butterworth pole pairs (and a first-order section for odd orders), double-precision coefficient design, stable second-order sections and 64-frame coefficient refresh. The clean-room stage is disabled by default and runs its filter state while bypassed, with a 10 ms wet transition when enabled, preserving the existing signal path by default. This implements the Pro Butterworth order family, not proprietary Anti-Crush processing, Bessel/Chebyshev/Elliptic curves or spectrum-analysis UI.

The output path now uses Out Pan followed by the single Output master trim; the redundant Fader parameter and gain stage have been removed. LF and HF channel EQ bands now use bell/peaking responses with fixed Q=0.7071 rather than shelves.


## Order-transition refinement (1.2.3)

Changing the Cleansweep order now retains the previous HP/LP filter state and crossfades to the new Butterworth cascade over 10 ms. Newly activated sections are initialized safely, while the previous cascade continues processing only during the transition. Cutoff glide, bypass smoothing and the original first filter remain unchanged.


**Reference:** [Brainworx bx_cleansweep Pro manual](https://files.plugin-alliance.com/products/bx_cleansweep_pro/bx_cleansweep_pro_manual.pdf). This StrattTrack implementation deliberately reproduces the Butterworth 1st–6th-order HP/LP family only; it does not claim the Pro's other prototype families or Anti-Crush behavior.


## Input gain consolidation (1.2.4)

The separate −24 to +24 dB Input trim and its gain stage have been removed. Preamp is now the first INPUT-page control and the only active user input-gain stage after Console7. The former `input` parameter ID remains as a zero-range, non-automatable compatibility slot at index 1; it is not displayed, mapped to an MPC Sample knob, or read by the DSP. All 50 parameter positions, factory-program values and later parameter IDs remain unchanged.


## Realtime polarity fallback (1.2.5)

The 1 ms fallback coefficient and 20 ms zero-crossing timeout are now calculated once in `prepare()` from the validated sample rate, rather than recalculating an exponential and timeout conversion inside the per-sample polarity-switch path. The click-safe zero-crossing behavior, timeout duration, fallback trajectory, parameter identity and audio transfer remain unchanged; this removes avoidable transcendental work from the real-time callback.


## Hybrid valve voicing (1.2.7)

The permanent parameter-free valve stage blends normalized ECC83/12AX7-like high-mu and 6SN7-like medium-mu triode curves (72/28), with asymmetric C2 soft knees, exact hybrid antiderivative ADAA, and subtle 18 kHz nonlinear-residual softening. Its permanent operation and parameter-free transfer are unchanged; it is implemented internally as Circuit Mix's final voicing substage; no parameter IDs or Q-Link mappings were added. This is an original curve-informed voicing model, not a component-level simulation or measured vintage-valve capture; see `DSP-NOTES.md` for equations, electrical anchors, references and limitations.


## Correlation confidence floor (1.2.8)

The 50 ms stereo correlation estimator now ignores its negative-correlation
safeguard while either channel's smoothed mean-square level is below −90 dBFS
(`1e-9` mean square). This prevents silence and quantization residue from
driving an unnecessary Side reduction. The M/S equations, mono fold-down,
width range, pan law and all existing parameter IDs remain unchanged.


## Mono Compatibility (1.3.0)

The IMAGER page provides a three-mode mono-protection control. Off bypasses this additional protection. Auto monitors a dedicated 20 ms normalized L/R correlation estimate after Bass Mono and Correlation, before Width, and progressively reduces Side only when correlation reaches or falls below the adjustable negative threshold (0–100%, default 50% = rho −0.5); it reaches zero Side at rho −1. Full sets Side to zero at that same Imager position. Protection engages over 5 ms and restores width over 100 ms; Mid is never altered. The general Correlation control retains its independent 50 ms estimator. Auto reduces correlation-related mono risk but cannot guarantee compatibility for every downstream nonlinear or time-varying process; Out Pan remains a separate downstream balance control. The existing Correlation safeguard and Bass Mono remain independent controls. The two new parameters are appended after all 50 existing parameter slots; prior IDs, presets and MPC Sample mappings retain their indices.

## Stereo image refinements (1.2.9)

Phase L/R remains a zero-crossing polarity inversion with a bounded DC fallback; Invert L-R smoothly reverses Side while preserving Mid. Width remains mono-sum invariant and equal-power Pan retains its constant-power law. Pan, Width and M/S inversion automation now refreshes every 64 frames with elapsed-frame smoothing rather than stepping once per host callback. Bass Mono now uses a dedicated second-order Butterworth high-pass on Side (12 dB/octave, 20–400 Hz), keeping the centre signal unchanged; the design is informed by Maselec MTC-1X elliptical filtering and Drawmer 1976 low-band width practice, without claiming exact hardware emulation.


## 16-band graphic EQ (1.5.1)

The former four-band parametric EQ audio path is replaced by sixteen stereo-linked RBJ peaking filters at fixed logarithmic centres: 20, 31.5, 50, 80, 125, 200, 315, 500, 800, 1250, 2000, 3150, 5000, 8000, 12500 and 20000 Hz. Each slider spans −12 to +12 dB. Gain-adaptive bandwidth follows a smoothstep law from 1.9 octaves toward each band's actual fractional-octave spacing; the RBJ bilinear-transform relation converts that bandwidth to Q using the centre frequency and sample rate, with a Nyquist-margin cap for the 20 kHz band at 44.1/48 kHz. Cuts and boosts are symmetric, and 0 dB remains exactly unity. Gain is smoothed over 10 ms and coefficients refresh every 64 frames. This is a minimum-phase IIR cascade with no added latency and no audio-thread allocation. The obsolete ten four-band EQ parameters and their parameter slots are removed. The active 16-band Graphic EQ exposes only its sixteen gain controls. See `GRAPHIC-EQ-RESEARCH.md` for hardware/software comparisons and limitations.


## Drive/Circuit quality update (1.6.0)

The rational saturation now uses a first-order antiderivative average instead of a point-sampled waveshaper, reducing alias foldback without oversampling latency or extra host buffers. Its primitive uses a range-reduced polynomial log approximation; the audio callback performs no logarithm, allocation, locking or I/O. Stereo state is independent, inputs are bounded and non-finite samples reset local history. This is an alias-reduced digital model, not a claim of zero aliasing or analogue hardware identity.


## Console7 denormal-state hardening (1.5.3)

The shared Airwindows Console7 input stage flushes recursive biquad and ADAA-history values below 1e-30 to exact zero. This avoids subnormal slowdowns on ARM during long decays and near-silence; the threshold is far below the representable audio floor and does not alter audible programme material. Existing non-finite recovery, bounded input, Airwindows MIT attribution and the EQ coefficient-stability guard remain intact. A dedicated compiled C++ regression exercises Console7 across 8–384 kHz, five fader positions, sustained tones, malformed host samples and recovery.


## Numerical stability update (1.5.2)

The peaking-biquad design now normalizes coefficients in double precision and rejects non-finite or non-Schur-stable denominator coefficients before they reach the audio state; a rejected update retains the last valid filter. Adaptive bandwidth-to-Q conversion and bell coefficient design use double-precision intermediates, reducing rounding sensitivity in the upper bands near Nyquist. No parameters, parameter order, presets, filter topology, or nominal frequency centres change.


## StrattTrack 1.9.9 — post-EQ dynamics detection

The linked Gate and Compressor now derive their shared peak detector from the actual signal after the serial HP/LP, Cleansweep, Pultec and 16-band graphic EQ stages. Previously, the audio was correctly filtered but the detector accidentally read the stale pre-filter/pre-EQ channel variables, so EQ cuts/boosts did not influence threshold decisions. The gain computer now follows the processed programme level, matching the documented signal path. Parameter IDs, ranges, smoothing times, presets, saved state and UI mappings are unchanged.


## StrattTrack 1.9.10 — upper graphic-EQ centre accuracy

Corrected the internal frequency clamp for the 16-band graphic EQ to use the same 0.49 × sample-rate design margin as its availability guard and stable biquad designer. At 44.1 kHz, the 20 kHz band is now centred at its nominal 20 kHz frequency instead of being silently shifted to 19.845 kHz. Bands above the representable 0.49 × Fs limit remain saved but are bypassed, as before. No parameter identity, range, state, preset or UI mapping changed.


## StrattTrack 1.9.11 — Out Pan on mono hosts

The output-balance law is now applied before both stereo output and mono fold-down. Previously, a host exposing one output channel bypassed the Out Pan gains entirely, making the control ineffective in that host configuration. The stereo balance law and master Output gain are unchanged; parameter identity, range, presets and saved state remain compatible.


## StrattTrack 1.9.12 — Pultec 20 kHz attenuation corner

The exact digital one-pole shelf splitter now accepts a 0.49 × Fs corner, matching the graphic-EQ upper-band design margin. This keeps the selectable 20 kHz Pultec high-attenuation turnover at 20 kHz at a 44.1 kHz host rate instead of clamping it to 19.845 kHz. The closed-form coefficient still places the one-pole low-pass at exactly −3.0103 dB at its applied corner; coefficient stability and all low-frequency choices remain unchanged.


## StrattTrack 1.9.13 — Full mono-protection gain law

Full Mono Compatibility attenuates the Side component at the Imager stage and again after the channel-local nonlinear colour stages, so residual Side generated by unequal channel histories is also constrained. Both points now apply the square root of the same smoothed target gain. In the linear path their product is exactly the requested Side gain, rather than its square; this removes the unintended extra narrowing and preserves the existing 5 ms engagement / 100 ms recovery trajectory. Auto and Off modes, Mid level, parameter IDs/order, ranges, presets, saved state and UI mappings are unchanged. The regression check sweeps the full 0–1 target range and verifies the two-stage gain product.


## 1.9.19 lower-cost Drive automation integration

The Drive/Circuit ADAA retains the same rational transfer, input/Drive trajectory, adaptive five-point Gauss–Legendre integrator and maximum recursion depth. Its relative refinement threshold is relaxed from 1e-9 to 1e-7 after independent full-range Simpson comparisons showed the tested automation ramps remain within 2e-6 absolute error (worst observed error below 3e-7). This avoids unnecessary recursive subdivisions on already-converged intervals, reducing quadrature work on the deterministic full-range automation sweep without changing the steady-Drive analytic ADAA, control smoothing, parameters, presets, latency or signal flow. The hard worst-case evaluation budget remains 310 transfer evaluations per channel for a zero-crossing interval.

Validation target: StrattTrack 1.9.22.


## Sampler Taste

The optional Sampler Taste control adds a restrained vintage sampler-converter character before the permanent Valve stage: progressively coarser 16-to-12-bit quantization, gentle 14.5 kHz reconstruction shading and low-order asymmetric warmth. It is fully off by default; 0% is a transparent bypass. The control is deliberately subtle at low settings and can be pushed for more obvious 1990s-style grain. This is an original digital colour model, not an exact emulation of a named sampler.

### Tape verification

The deterministic regression is `tools/test_stratttrack_tape.cpp`. It checks exact 0% bypass, level-dependent saturation, magnetic-memory history and reset, non-finite input recovery, and finite output from 8 kHz through 192 kHz. The project CI runs it with C++11, optimization and warnings-as-errors before the SDK's native/ARM32/ARM64 build, UI generation, host-simulator matrix and package validation.
