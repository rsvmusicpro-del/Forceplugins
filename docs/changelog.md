## StrattTrack 1.9.58 — focused Colour workflow and output cleanup

- Remove True Peak and integrated Loudness readouts, their transient host parameters, DSP implementation, regression and project documentation. Keep the live Comp GR readout.
- Reorder Colour controls and row-based Q-Link groups to keep Drive/model/bass protection together, Sampler Taste/model together, then Tape and Velvet in the documented DSP sequence.
- Keep the existing audio processing order and all sound-shaping controls; preserve parameter IDs/order through Comp Detector, presets, UID and MPC Sample 3+3 hardware knob mapping.
- Update plugin/host version metadata to 1.9.58.

## StrattTrack 1.9.55 — selectable peak / RMS compressor detection

- Add a Dynamics-page Peak/RMS selector, retaining Peak as the default for backward-compatible sessions.
- Add a parallel stereo-linked 10 ms power average and a separate user-timed attack/release envelope; RMS compares the square root of averaged max-channel power against the existing amplitude threshold.
- Bound samples before squaring and flush denormal power state. Hard-panned signals retain threshold calibration.
- Append one parameter; preserve prior parameter identities/order and the MPC Sample Knob FX mapping.

## StrattTrack 1.9.54 — selectable Drive circuits and sampler voicings

- Add six interpolated Drive circuit profiles, with ADAA integration of signal, Drive automation and model changes.
- Add continuous 140 Hz clean-bass protection ahead of the nonlinear Drive stage.
- Add Classic, MPC60-inspired, SP-1200-inspired and S950-inspired Sampler Taste profiles with precomputed converter/filter voicings.
- Append three parameter IDs without changing any existing parameter, preset, automation or MPC Sample Q-Link identity.
- Add independent numerical and runtime regression coverage; bump plugin and host-reported version to 1.9.54.

## StrattTrack 1.9.51 — magnetic Tape coloration

- Add a zero-default, smoothed Tape control immediately after Sampler Taste and before Valve.
- Implement original low-CPU rational soft saturation, bounded magnetic-memory feedback, playback-head high-frequency shading and a restrained low-frequency head bump.
- Append the parameter to preserve all prior IDs and indices; expose it on the Colour page.
- Document tape-machine references, magnetic recording principles, equations, licence boundaries and the future DSP roadmap in `docs/stratttrack-tape-dsp.md`.

## StrattTrack 1.9.50 — obsolete EQ and parameter cleanup

- Remove the obsolete four-band EQ parameter definitions and all unused parameter slots (`input`, the ten EQ parameters and `comp_mix`).
- Rename the MPC pages to Pultec EQ and Graphic EQ; reorder Imager controls to follow the DSP flow.
- Keep all useful controls host-automatable; Comp GR remains non-automatable telemetry.
- Update the manifest and MPC hardware knob indices for the compact parameter list.

## StrattTrack 1.9.49 — lower-cost variable-Drive ADAA

- Replace the five-point recursive automation quadrature with eight-point Gauss-Legendre integration and bounded depth-two refinement.
- Reduce worst-case evaluations from 310 to 112 per channel for a zero-crossing input interval while preserving the independent full-range ADAA accuracy contract.
- Leave steady-drive transfer, plugin identity, parameter/state compatibility, presets, Q-Link mappings and latency unchanged.
- Bump plugin and host-reported version to 1.9.49.


## StrattTrack 1.9.47 — Input pan and Console Fader order

- Move Pan L/R from Imager to Input and place Console Fader as the last Input control.
- Reorder the actual DSP chain so the dual-input pan matrix precedes Console7; preserve the existing parameter IDs/order, saved preset vectors, automation identity and latency.
- Add contract assertions for the Input/Imager page layout and the Pan L/R -> Console Fader signal order.
- Bump plugin and host-reported version to 1.9.47.

## StrattTrack 1.9.45 — mono-compatible stereo doubler

Add a one-switch mono-to-stereo doubler at the beginning of the Imager stage. One-channel host buses are centred; stereo buses are processed only when the full-band detector identifies balanced dual-mono material. A parallel three-band all-pass decorrelator creates a high-passed Side signal, encoded as Mid ± Side so the immediate mono fold-down preserves the original Mid at unity gain. Engage/release is smoothed, the stage adds no latency, and existing stereo programme remains unchanged by the doubler. No historical parameter IDs/order, UID, presets or MPC Sample knob mappings change; the new boolean is appended and defaults OFF.

## StrattTrack 1.9.44 — compressor precision and Gain Reduction range

- Replace ratio-dependent curve reconstruction in the 64-frame audio control loop with ratio-independent soft-knee reduction and 0.05 dB gain lookup tables built once during plugin construction; move the GR logarithm to the 30 Hz meter worker.
- Keep the 6 dB soft knee, fourth-power overdrive grid, smooth ratio automation, linked-stereo detector, and the same attack/release detector envelope.
- Extend the transient, non-automatable Comp GR telemetry/display range from 60 dB to 132 dB; retain its existing parameter ID, index, UI slot and state exclusion.
- Add runtime audio-output regressions below/inside/above the knee, for equal stereo-linked gain under asymmetric channel levels, and for real compressor attack/release timing.
- Bump plugin and host-reported version to 1.9.44.

## StrattTrack 1.9.43 — finite-safe precision summing

- Harden normalized crossfades against NaN and out-of-range mix automation while preserving exact dry/wet endpoints.
- Keep matrix products, Mid/Side decoding and mono fold-down in double precision until the float bus boundary; contain NaN/Inf and float-range overflow without changing normal finite programme samples.
- Extend the compiled summing regression for cancellation, endpoint transparency, malformed controls, non-finite inputs and extreme float values.
- Preserve all parameter IDs/order, presets, Q-Link mappings, latency and normal signal-flow behaviour.
- Bump plugin and host-reported version to 1.9.43.

## StrattTrack 1.9.40 - Cleansweep transition automation continuity

- Retune the outgoing HP/LP cascade at each bounded control update while its order crossfade is active.
- Preserve recursive filter state while changing coefficients; keep the initial unconfigured path neutral.
- Add compiled regressions for HP and LP cutoff automation during outgoing-path transitions, plus static integration checks.
- Preserve parameter identity, presets, Q-Link mapping, latency and steady-state transfer.
- Bump plugin and host-reported version to 1.9.40.

## StrattTrack 1.9.39 - sample-rate-aware graphic EQ

- Bypass EQ2 graphic-EQ bell bands at/above 0.49 × Fs instead of folding unavailable 8-20 kHz bands into the audible upper midrange.
- Preserve active 20 kHz response at 44.1 kHz and clear recursive state on bypass transitions.
- Add regressions for exact bypass at 8 kHz, active +6 dB at 20 kHz / 44.1 kHz and clean state re-entry.
- Bump plugin and host-reported version to 1.9.39.

## StrattTrack 1.9.38 - sample-rate-aware EQ and colour voicing

- Bypass Pultec HF boost/attenuation, Warmth high shelf, Valve shading and Velvet shading when their selected/nominal corner is above 0.49 × Fs instead of folding it into the audible band.
- Preserve the original response for representable frequencies and use exact unity for unavailable branches.
- Add compiled tests for high-frequency bypass, 16 kHz Pultec boost at 44.1 kHz and state recovery.
- Bump plugin and host-reported version to 1.9.38.

## StrattTrack 1.9.37 - near-Nyquist low-pass transparency

- Prevented the standard LP and Cleansweep LP from silently clamping above-limit corners down to 0.45 times Fs, which darkened the default 22 kHz setting at 44.1/48 kHz.
- Added transparent bypass at/above 0.49 times Fs while preserving active Butterworth corners below that limit and leaving HP behavior unchanged.
- Clear recursive state on bypass transitions to prevent stale filter memory from leaking back into the signal.
- Added exact-bypass and representable 22 kHz corner regressions for the standard LP and Cleansweep orders 1-6.
- Corrected the Imager audio-simulation model to match the production covariance ceiling for nonzero sub-floor Side energy.
- Bump plugin and host-reported version to 1.9.37.

## StrattTrack 1.9.36 — Input DC conditioning

- Added independent 2 Hz DC blockers before Preamp on both input channels.
- Prevents converter/input DC offset from being amplified into the Console7 nonlinear input stage.
- Preserves 20 Hz bass response within 0.1 dB; no added latency, controls, preset changes or parameter remapping.
- Added sample-rate, DC rejection, passband, invalid-sample and reset regression coverage.

## StrattTrack 1.9.32 — block-rate Cleansweep parameter snapshots

- Read the HP and LP enable parameters once per 64-frame control chunk instead of performing two atomic reads for every audio sample.
- Preserve the existing per-sample 10 ms smoothing, filter coefficients, transition behaviour, parameter IDs/order, presets, saved state and latency.
- Add a static DSP-contract regression that rejects per-sample reads of these enable parameters.
- Bump plugin and host-reported version to 1.9.32.

## StrattTrack 1.9.31 — transparent hybrid-triode Valve voicing

- Move the Valve DC servo and HF shade entirely onto the nonlinear harmonic residual; preserve the original dry programme path.
- Subtract the matching first-order ADAA identity midpoint to prevent the ADAA half-sample response from changing the clean path.
- Preserve the existing hybrid ECC83/6SN7 transfer, asymmetric harmonic profile, 72/28 voicing blend, fixed stage placement and all host-state mappings.
- Add a compiled C++ regression for transparent dry path, DC rejection, headroom, malformed input recovery and stereo state isolation.
- Bump plugin and host-reported version to 1.9.31.

## StrattTrack 1.9.30 — residual-only Velvet coloration

- Correct the Velvet parallel blend to filter and add only the nonlinear saturation residual, rather than blending a low-passed copy of the entire programme; subtract the first-order ADAA identity midpoint so the colour path does not inherit linear phase/magnitude droop.
- Preserve the clean signal's small-signal gain/phase response while retaining ADAA even harmonics, the 3 Hz DC servo, 13.5 kHz residual shading, smooth amount and exact 0% bypass.
- Add a compiled C++ regression for neutral bypass, low-level clean-path invariance, harmonic generation, peak bounds, independent stereo state and non-finite recovery.
- Preserve all historical parameter IDs/order, ranges, display precision, presets, Q-Link mappings, signal order, latency and UID S4X3.
- Bump plugin and host-reported version to 1.9.30.

## StrattTrack 1.9.29 — Velvet warm-shaded coloration

- Add an independently adjustable Velvet colour stage after the existing Drive/Warmth/Clarity/Circuit/valve coloration and before output balance.
- Reuse the tested analytic ADAA rational transfer at a low drive ceiling for restrained even harmonics, with a 3 Hz DC servo and a parallel 13.5 kHz top-softening pole.
- Smooth the new 0–100% control; exact 0% bypass; independent stereo state; no added latency or audio-thread allocation.
- Append the new parameter after all historical IDs and add neutral values to factory programs; add it to the Coloration page.
- Bump plugin and host-reported version to 1.9.29.

## StrattTrack 1.9.28 — cached Coloration coefficient design

- Cache Warmth/Clarity RBJ shelf and bell coefficients against the smoothed control values; skip redundant coefficient design on unchanged 64-frame blocks.
- Update clean/driven paths and both stereo channels together while preserving independent recursive filter memories.
- Invalidate on reset/prepare; preserve all filter curves, smoothing, parameter identities/order, precision, presets, Q-Link mappings, latency and audio transfer.
- Bump the plugin and host-reported version to 1.9.28.

## StrattTrack 1.9.27 — Pultec low-frequency interaction calibration

- Re-centre the fitted low-frequency boost/attenuation interaction contour at 10 × the selected CPS frequency, matching Pulse Techniques' published description of the signature dip about one decade above the low shelf.
- Retain the measured √2 offset between boost and attenuation shelf turnovers, all existing Pultec control ranges and precision, parameter IDs/order, presets, Q-Link mappings, latency and DSP signal order.
- Expand independent complex-frequency regression coverage for all LF selector settings, HF resonant peak settings, bandwidth endpoints and HF attenuation shelf endpoints across 44.1–384 kHz.
- Bump the plugin and host-reported version to 1.9.27.

## StrattTrack 1.9.25 — asymmetric Drive harmonics

Drive/Circuit now adds a restrained, Drive-scaled even-harmonic component to its existing rational soft-saturation curve. The asymmetry is zero at Drive=0 and rises smoothly to 5.5% at full Drive, adding a subtle second-harmonic character without changing the existing control layout, parameter IDs, automation range, presets, or signal order. The ADAA antiderivative now includes the exact integral of the squared saturation branch; a cancellation-safe small-signal series and the existing adaptive input/Drive trajectory integration keep the new component antialiased under fast automation. The downstream 3 Hz DC servo removes the asymmetric transfer's DC component. Independent numerical tests compare the transfer and integrated output against high-resolution Simpson references.

## StrattTrack 1.9.24 — finite-safe host output boundary

A final finite-value guard now protects every host output channel, including mono fold-down, after the master gain. Finite programme samples pass through unchanged; NaN and positive/negative infinity are replaced with silence rather than being sent to the MPC host. This is a last-resort bus boundary and does not alter normal gain staging or the internal DSP signal flow. Regression tests cover finite values and all non-finite float classes.

## StrattTrack 1.9.23 — finite-safe M/S sample boundary

The shared M/S matrix now contains non-finite channel samples locally (invalid samples become silence), treats a non-finite Side gain as transparent unity, and bounds the Side gain to the Imager's supported 0–200% range. Double-precision matrix arithmetic remains in place and the final float conversion is bounded to the representable float range. Valid in-range programme material is unchanged. Regression coverage includes NaN/Inf in either channel, invalid gain, and the maximum supported Width.

## StrattTrack 1.9.22 — bounded mono-side gain recovery

Validation is required on this exact branch head before packaging.

The shared M/S safety-gain smoother now validates its state, target and attack/release coefficients before interpolation. Invalid state or target values fail toward neutral unity, invalid coefficients hold the current safe gain, and the result is constrained to [0, 1]. This prevents malformed detector state from propagating NaN, overshoot or unintended Side polarity into the output. Valid finite in-range operation is mathematically unchanged; the general Width control remains independent and may still widen Side above unity.

## StrattTrack 1.9.21 — reject invalid correlation power domains

- Require non-negative activity floor and strictly positive L/R mean-square powers before normalized-correlation evaluation.
- Return neutral correlation for invalid power-domain inputs; preserve the valid double-precision estimator and all live detector/audio settings.
- Add regression vectors for negative powers, invalid floors, zero power and valid zero-floor operation.

## StrattTrack 1.9.20 — robust mono-correlation math

- Route the 20 ms Auto Mono Compatibility detector through the shared normalized-correlation helper.
- Use double-precision denominator arithmetic, finite/quiet-window guards and physical rho clamping consistently across both correlation controls.
- Add regression vectors for large finite powers and asymmetric channel energy; preserve the detector threshold, timing, parameter identities and signal path.

## StrattTrack 1.9.19 — lower-cost Drive automation integration

- Relax the adaptive ADAA refinement tolerance from 1e-9 to 1e-7 to avoid needless Gauss–Legendre subdivisions on already-converged Drive automation intervals.
- Preserve the rational transfer, parameter smoothing, analytic steady-control ADAA, depth-three recursion limit, zero-crossing split, 2e-6 independent Simpson regression threshold, parameter/state contract and latency.
- The deterministic full-range reference sweep remains below 3e-7 absolute error while reducing average quadrature evaluations on that sweep; worst-case work remains statically bounded.

## StrattTrack 1.9.14 — Full Mono output-balance protection

- Apply Out Pan before the final Full-mode Side guard so asymmetric output balance cannot recreate stereo Side after the Imager's mono-protection stage.
- Reuse the existing smoothed mono-safety gain; add no detector, parameter, latency or audio-thread allocation.
- Preserve Off/Auto output-balance behaviour, all 73 parameter identities/order, presets, Q-Link mappings and saved-state compatibility.

## StrattTrack 1.9.7 — bounded Drive automation CPU cost

- Cap adaptive five-point Gauss–Legendre refinement in the Drive/Circuit ADAA at depth three, reducing the worst-case quadrature work from 2,550 to 310 transfer evaluations per channel per input/Drive interval, including a zero-crossing split.
- Retain the same rational transfer and steady-state analytic ADAA; verify automation accuracy against the independent high-resolution Simpson reference sweep at a 2e-6 absolute tolerance.
- Preserve all parameter IDs/order, defaults, presets, MPC Sample mappings, UI, saved-state compatibility and latency.

## StrattTrack 1.9.6 — seven-page workflow and signal-chain correction

- Reorganize the MPC interface into Input, Imager, EQ1, EQ2, Dynamics, Coloration and Output.
- Reorder the DSP to the requested chain, including Bass Mono → Correlation → Mono Compatibility → Width and Drive → Warmth → Clarity → Circuit Mix.
- Apply stereo protection to the live M/S signal before Width and feed output balance from the fully processed audio channels.
- Preserve all 73 parameter slots, IDs, ranges, defaults, programs, Q-Link mappings, saved-state layout and reported latency; bump plugin version to 1.9.6.
- Update the static contract to enforce the seven-page layout and signal-stage ordering. Native/ARM build, host-simulator and hardware listening validation remain required before release.

## StrattTrack 1.9.4 — musical negative-correlation control

- Replace the linear negative-rho Side reduction with a smooth soft knee: transparent through rho = -0.15, reaching selected maximum depth by rho = -0.90.
- Smooth Side-gain engagement over 8 ms and recovery over 120 ms to avoid image flutter around the knee; preserve Mid and mono fold-down level.
- Keep the separate final Mono Compatibility detector and transfer independent; preserve all parameter IDs/order, presets, Q-Link mappings, latency and project-state compatibility.

## StrattTrack 1.9.1 — precision summing

- Evaluate stereo matrix products and parallel/transition blends in double precision before returning to the float audio bus, reducing intermediate rounding and cancellation error.
- Preserve linear mix laws, exact endpoints, gain staging, parameter IDs/order, presets, Q-Link mappings, latency and project-state compatibility.

## StrattTrack 1.9.0 — faster final mono-compatibility response

- Give the final post-valve Mono Compatibility safeguard its own 20 ms normalized-correlation estimator; retain the general Correlation control’s 50 ms response.
- Preserve 5 ms Side-protection engagement, 100 ms width recovery, Mid invariance and all existing controls.
- Update plugin metadata and regression contract to version 1.9.0; no parameter IDs/order, presets, Q-Link mappings, latency or saved-state changes.

## StrattTrack 1.8.9 — complete host-block processing

- Process all positive host callback frames instead of truncating at 2,048 samples; retain 64-frame internal DSP/control chunks and test host blocks through 4,096 frames.
- Change VST tail metadata from “no tail” to “unknown” to avoid host-side truncation of stateful recursive-filter and dynamics/colour decay.
- Preserve parameter IDs/order, presets, UI mappings, plugin UID, DSP transfer and reported latency.

## StrattTrack 1.8.8 — stereo control precision

- Increase Pan L/R, Out Pan, Width, Correlation and Mono Threshold readout precision to three decimal places.
- Display Bass Mono cutoff frequency to 0.1 Hz while preserving its logarithmic parameter mapping.
- Keep parameter IDs/order, ranges, defaults, presets, smoothing, DSP transfer and saved-state compatibility unchanged.

## StrattTrack 1.8.7 — fine-grained control readouts

- Extend two-decimal readout precision across continuous gain, dynamics, pan, mix, width, tone and timing controls.
- Preserve the four-decimal Console Fader readout and 0.01 dB graphic-EQ fader readouts.
- Keep normalized floating-point host mapping, parameter identity/order, ranges, defaults, presets, DSP and automation behavior unchanged.

## StrattTrack 1.8.6 — precision faders and parameter readout

- Give Console Fader a dedicated unipolar horizontal film-strip fader and precision knob overlay.
- Add precision knob overlays to all sixteen bipolar graphic-EQ faders and display EQ gain to 0.01 dB (from 0.1 dB); Console Fader readout displays four decimal places.
- Preserve all parameter IDs/order, ranges, defaults, presets, DSP transfer, plugin UID and MPC Sample mappings.

## StrattTrack 1.8.5 — gate hold and parallel compressor blend

- Add 0–250 ms Gate Hold (40 ms default) after the fast hysteretic detector to preserve short tails and transient gaps.
- Add 0–100% Comp Mix (100% default) for parallel/New-York compression while keeping the gate active on both paths.
- Append both controls without changing historical parameter IDs/order, UID, presets, telemetry or MPC Sample mappings.
- Add runtime checks for hold timing and dry/parallel/wet compressor behavior.

## StrattTrack 1.8.2

- Replace the Pultec low/high first-order split-filter exponential approximation with the exact digital one-pole -3 dB corner. This corrects the 5/10/20 kHz high-attenuation frequencies near Nyquist; the 10 kHz setting previously landed near 12.43 kHz at 44.1 kHz. Apply the same mapping consistently to low boost and low attenuation, bounded to 0.45 × sample rate.
- Add independent frequency-response regression checks for all Pultec frequency selections at sample rates from 8 to 384 kHz; preserve all 71 parameter IDs/order, presets, mappings, topology and latency.

## StrattTrack 1.7.9

- Make Drive/Circuit ADAA automation-aware by integrating the linearly interpolated input and smoothed Drive trajectory with bounded five-point Gauss–Legendre quadrature when Drive changes; retain analytic antiderivative ADAA for steady controls.
- Split quadrature at input zero crossings and scale its bounded subdivision count with signal magnitude; add independent high-resolution Simpson comparisons for rising/falling Drive ramps and hot signal levels. Preserve the rational static transfer, parameter identities/order, clean bypass, latency and real-time safety.

## StrattTrack 1.7.8

- Extend denormal flushing to shared Butterworth filters, the variable-order Cleansweep cascade, Circuit ADAA history and the permanent valve/DC state; audible transfer, filter coefficients and control ranges remain unchanged above the -600 dBFS threshold.
- Add a compiled impulse-tail regression proving that recursive filters reach exact silence without retaining sub-threshold nonzero output; preserve UID, all 71 parameter identities/order, presets and MPC Sample mappings.

## StrattTrack 1.7.7

- Flush subnormal recursive biquad delay state and output values below 1e-30 after finite-value checks, avoiding unnecessary ARM denormal slow paths during long decays and near-silence.
- Add standalone numeric-boundary regression coverage and enforce integration in the StrattTrack source contract test.

## StrattTrack 1.7.6

- Retain double precision through RBJ resonant-boost and shelf coefficient design before validated float storage, reducing avoidable rounding near Nyquist.
- Add independent response and pole-stability regressions across 8–384 kHz at the supported 0.45 × sample-rate upper design boundary.

## StrattTrack 1.7.5

- Queue the latest HP/LP order request while a Cleansweep crossfade is active; keep the active filter order fixed until the 10 ms one-pole transition settles, preventing rapid automation from discarding the old shadow path and producing a level jump.
- Add a runtime regression that retargets the order during an active transition and compares the output against an unchanged reference instance.

## StrattTrack 1.7.4

- Advance dynamics thresholds/range/ratio/makeup, Drive and the Pultec control bank in bounded 64-frame chunks; remove host-callback-size-dependent near-instantaneous jumps from nominal 10 ms control smoothing.
- Refresh the Pultec coefficient bank and compressor ratio LUT at the same bounded cadence; add a real-time regression comparing compressor-makeup automation at 32-, 128- and 512-frame callbacks.

## StrattTrack 1.7.3

- Fix the shared Console7 input-filter sample-rate guard so exactly 8 kHz uses 8 kHz coefficients, consistent with the plugin's supported lower boundary.
- Preserve all graphic-EQ parameter values but bypass bands above 0.49 × sample rate instead of stacking several inaudible bands at the same Nyquist-clamped frequency; add independent runtime and transfer-function regressions at 8 kHz.

## StrattTrack 1.7.2

- Cap the permanent valve residual-smoothing cutoff and Pultec HF-attenuation smoothing cutoff at 0.45 × sample rate, preventing above-Nyquist one-pole coefficients at low supported rates.
- Extend full-chain host simulation to 8 kHz and add a deterministic combined-control render that activates every automatable parameter together; preserve all parameter IDs/order and the MPC Sample mappings.

## StrattTrack 1.7.1

- Publish compressor gain-reduction telemetry through an atomic audio-thread snapshot and a bounded 30 Hz host-notification worker; never call the host from the real-time audio callback.
- Start the worker only after the host has attached the effect during prepare(), stop it cleanly on destruction, and preserve the existing 71 parameter IDs, transient state semantics and audio signal path.
- Make the UI generator reject editable/discrete readout configurations and exclude readout-only slots from Q-Link focus bounds.

## StrattTrack 1.7.0

- Add neutral-by-default Warmth and Clarity controls: broad low-body/high-shelf contour and low-mid/presence definition contour.
- Smooth both controls over 10 ms and refresh stereo-linked RBJ biquad coefficients at the existing 64-frame cadence; preserve zero-latency processing and real-time safety.
- Append both parameter IDs after compressor telemetry, extend presets, and retain every previous parameter index, UID and MPC Sample knob mapping.

## StrattTrack 1.6.1

- Add a live, non-automatable compressor gain-reduction readout (`Comp GR`) on the DYNAMICS page, expressed as positive dB magnitude and refreshed once per 64-frame chunk.
- Keep gate attenuation and makeup outside the displayed compressor-only value; preserve the audio transfer, all existing parameter IDs/indices and MPC Sample mappings.
- Add a compiled runtime regression for idle, compression, release recovery and dB display formatting; build and package all MPC targets in CI.

## StrattTrack 1.5.3

- Final PR-head validation rerun: no DSP or host-state changes beyond the release notes; see the PR checks for the full native/ARM and MPC simulator/package matrix.

- Flush Console7 recursive-filter and ADAA-history state below 1e-30 to prevent subnormal slowdowns on ARM during long decays and near-silence.
- Add compiled C++ stability/recovery coverage at 8.001–384 kHz, across five Console Fader positions, malformed inputs and post-fault recovery; run it in StrattTrack CI.
- Retain the 1.5.2 double-precision graphic-EQ design and quantized-coefficient Jury/Schur stability checks; preserve UID S4X3 and all host-state compatibility.

## StrattTrack 1.5.2

- Harden biquad coefficient updates with double-precision normalization and second-order Jury stability checks on stored float coefficients; rejected designs preserve the last known-good filter state.
- Evaluate adaptive graphic-EQ bandwidth-to-Q conversion and peaking-bell design in double precision, reducing rounding sensitivity near Nyquist.
- Preserve all 16 fixed centres, gain ranges, parameter IDs/order, preset compatibility and 64-frame coefficient refresh cadence.

## StrattTrack 1.5.1

- Replace linear interpolation in Q with a smoothstep gain-to-octave-bandwidth law, narrowing from 1.9 octaves toward each band's actual fractional-octave spacing as cut/boost increases.
- Convert bandwidth to Q with the RBJ bilinear-transform frequency-warp relation, and cap bandwidth against the available Nyquist margin so the top band remains finite and stable at 44.1/48 kHz.
- Add independent checks for bandwidth symmetry, monotonic focus, centre gain, half-gain bandwidth and pole stability across all sixteen bands at 44.1/48/96 kHz; preserve all parameter IDs/order and MPC Sample mappings.

## StrattTrack 1.5.0

- Upgrade the 16-band graphic EQ from fixed-Q to gain-dependent proportional-Q: subtle moves remain broad and larger cuts/boosts progressively focus, matching classic analogue graphic-EQ interaction while retaining symmetric boost/cut and exact unity at 0 dB.
- Keep the Pioneer DEH-P8850MP documented 16-band frequency layout, ±12 dB range, stereo-linked RBJ cascade, 10 ms smoothing, 64-frame coefficient refresh, minimum-phase response and zero added latency.
- Add independent proportional-Q curve, centre-gain and pole-stability checks across all sixteen bands and 44.1/48/96 kHz sample rates; bump StrattTrack to 1.5.0.

## StrattTrack 1.3.1

- Harden the permanent hybrid triode ADAA stage: non-finite input clears its per-channel nonlinear/DC memory and emits silence for that sample; finite input is bounded to ±64 before antiderivative evaluation.
- Add an independent numerical regression suite for the hybrid ECC83/6SN7 transfer, antiderivative derivative, ADAA divided differences, all branch knees, and short-interval quadrature stability.
- Run the new regression suite in the StrattTrack GitHub Actions workflow; preserve all 52 parameter IDs/order, presets, UI and MPC Sample mappings.

## StrattTrack 1.2.9

- Replace first-order Bass Mono Side extraction with a dedicated second-order Butterworth Side high-pass (12 dB/octave), leaving Mid and mono fold-down untouched.
- Refresh input/output Pan, Width, Invert L-R and Bass Mono controls every 64 frames using elapsed-frame 10 ms smoothing, preventing host-block-sized stereo-image automation steps.
- Preserve discrete zero-crossing Phase L/R polarity inversion, raised-cosine Mid-preserving L-R inversion, equal-power pan and the existing 50 parameter IDs/order, presets, UI and MPC Sample mappings.
- Document Maselec MTC-1X, Drawmer 1976, Dangerous Music S&M hardware design references and independent response/mono-invariance tests.

## StrattTrack 1.2.8

- Gate the negative-correlation Side safeguard below −90 dBFS RMS on either channel, preventing near-silence/quantization residue from being treated as a reliable stereo relationship.
- Preserve the 50 ms normalized correlation estimator, Mid/Side reconstruction, mono fold-down, Width range, pan law, polarity transition, all 50 parameter IDs/order, presets and MPC Sample mappings.
- Document hardware references, mathematical invariants, mono-compatibility acceptance criteria and the distinction between polarity inversion and continuous phase rotation.

## StrattTrack 1.2.6

- Refresh LF/LM/HM/HF RBJ biquad coefficients every 64 frames instead of once per host callback; advance their 10 ms smoothers using the actual chunk length to reduce zipper-like automation steps at large host block sizes.
- Preserve static EQ response, neutral settings, all 50 parameter IDs/order, factory programs, and MPC Sample 3+3 mapping.

## StrattTrack 1.2.4

- Remove the active −24…+24 dB Input trim and gain multiplication; Preamp becomes the only active user input-gain stage after Console7.
- Retain the former `input` ID as a hidden, zero-range, non-automatable compatibility tombstone at parameter index 1, preserving all 50 parameter indices, factory-program values and saved-state IDs.
- Remap MPC Sample SHIFT knob 1 to Preamp (parameter 2); keep Output, HP Freq and LP Freq mappings unchanged, as well as Drive and Circuit.
- Expand compressor gain-computer lookup to 1,024 fourth-power intervals over 1×–8,388,608× detector overdrive, preserving the hard-knee law and sub-0.2% interpolation error.
- Adopt the shared native MPC red UI kit and preserve the full six-page/Q-Link layout.
- Update INPUT Q-Link ordering, documentation and regression assertions for the compatibility slot, absence of the Input gain path and expanded compressor range.

# Changelog

## StrattTrack 1.9.5 — frequency-aware mono-compatible width

The INPUT Correlation safeguard now evaluates L/R correlation above the Bass Mono crossover, so low-frequency anti-phase energy does not collapse healthy upper-band stereo width. Low-frequency Side remains independently controlled by Bass Mono. The normalized detector is finite-safe and activity-gated; the M/S Mid path, parameter identities/order, saved state and host mappings remain unchanged.


## StrattTrack 1.2.5

- Precompute the 1 ms polarity-fallback coefficient and 20 ms zero-crossing timeout in `prepare()` using the validated sample rate.
- Correct the DSP notes: LF/HF channel EQ are peaking (bell) biquads, not shelves; add a contract assertion to prevent the implementation and engineering documentation drifting apart.
- Remove exponential evaluation and sample-rate-to-timeout conversion from the per-sample polarity-switch path; preserve zero-crossing behavior, fallback timing, parameter identity and DSP transfer.


## StrattPultek 1.9.5

- Move parameter 0 (Output) after the fixed nonlinear valve-colour stage so the MPC host's load-time parameter nudge changes level only, not saturation or harmonic content.
- Keep the dedicated Fader as the final signal-path multiplication.
- Add a regression contract check for the post-colour master-gain invariant.
- Preserve all 16 parameter IDs/order, factory programs, UI pages and MPC Sample 3+3 knob assignments.

## StrattPultek 1.9.4

- Guard every audio-path parameter read against NaN/Inf and clamp it to the declared control range before smoothing or selector conversion.
- Prevent malformed host automation from permanently contaminating smoother state or producing invalid frequency-selector indices; normal finite automation and the saved-project contract remain unchanged.
- Preserve parameter IDs/order, factory programs, UI pages and MPC Sample 3+3 knob assignments.

## StrattPultek 1.9.3

- Stabilized first-order ADAA for tiny intervals crossing the ±1/±2 polynomial knees with split five-point Gauss-Legendre integration, exact for the degree-eight asymmetric transfer on each segment.
- Added deterministic regression coverage for all four knees, both interval directions and widths from 1e-4 to 1e-10; retained the existing local Taylor and closed-form paths elsewhere.
- Preserved all parameter IDs/order, factory programs, UI pages and MPC Sample 3+3 knob assignments.


## StrattPultek 1.9.1

- Bound finite input samples to ±16.0 (24 dBFS) before recursive DSP to prevent pathological host values from overflowing filter or ADAA state while preserving normal programme headroom.
- Added final non-finite output containment with per-channel DSP-state recovery; NaN/Inf cannot propagate into the MPC mix bus.
- Preserved parameter IDs/order, presets, UI and MPC Sample knob assignments.

## StrattPultek 1.9.0

- Retained the first-order Cleansweep HP/LP topology and moved coefficient design to double precision with prewarped analog-prototype documentation.
- Added non-finite sample/state recovery to the recursive HP/LP filters and guarded incoming host samples before recursive DSP processing.
- Expanded filter verification across 44.1–192 kHz, -3 dB cutoff calibration, 6 dB/octave slopes, extreme cutoffs, long-run boundedness and NaN recovery.
- Preserved all 16 parameter IDs and indices, factory programs, MPC Sample 3+3 knob mappings, and the filter-before-EQ signal path.

All notable changes to the MPC Plugin SDK are recorded here, newest first.

## Unreleased (will become 1.1)

### Added

- **MPC Sample support: ability to build Knob FX.** Effect plugins run on the MPC Sample (firmware
  v1.4.0 or later, *Custom Plug-In Support* on); instruments do not. An effect's `plugin.json`
  gains `shortName`, `knobs` and `shiftKnobs`: the 3 + 3 parameters on the MPC Sample's knobs,
  which are the plugin's whole UI there. The effect template and StereoDelay include a mapping,
  the validator checks and prints it, and the deploy skill installs through the MPC Sample's
  microSD card in SD Card Access mode. See `docs/knob-fx.md`.
- **Optional background image per UI page**: a `ui.json` page can name a PNG (`background`)
  from `assets/`, drawn over the background colour and behind the controls.
- **`ui.json` `qlinkGroups`** (`"columns"` default, or `"rows"`): Q-Link group orientation for
  the whole plugin.
- New validator checks: Q-Link rectangles that cut through a control, run off the tab area or sit
  unevenly (also for hand-written skins).

### Changed

- Q-Link group rectangles are now computed from each group's controls with an equal 10 px gap on
  every side, instead of one fixed tall rectangle on every page that cut into knobs and switches.
- `gen_ui.py` warns, naming each control and the kit widget to use instead, when a UI that uses
  kit widgets still has generic sliders. Long choice lists use `knob` with the overlay `menu`
  (themed). Templates scaffold kit widgets (`knob`, `fader`, `switch`); SimpleSynth and
  StereoDelay no longer use sliders. Guidance now says never to use the plain slider in a themed UI.
- Skills and `AGENTS.md` ask after a clean build whether you want a test install on a standalone MPC,
  and must wait for a yes before installing, updating or removing anything. A clean build or an
  earlier yes is not permission.

### Fixed

- `gen_ui.py` warns when a page `background` image is missing from `assets/`.

## 1.0

First public release. An SDK for building instrument and effect plugins for
Akai MPC standalone hardware from a plain-language description, using an AI coding agent
(Claude Code or Codex), and installing them directly onto the MPC. Requires MPC OS 3.10.1 or
later with *External Plugin Support* enabled. Runs on MPC X, X SE, Live, Live II, One, One+,
Key 61, Key 37, Force (32-bit) and MPC Live III, MPC XL and later (64-bit).

- **Framework** (`framework/`): header-only `mpc_plugin.h` (parameters, MIDI, transport, state,
  programs), `mpc_vst2_abi.h` (clean-room description of the VST 2.4 binary interface),
  `mpc_resources.h`, and `dsp/` building blocks: oscillators, biquad/SVF/one-pole filters, ADSR,
  LFO, delay line, noise, smoothing, voice allocation, tempo helpers, MIDI CC and WAV helpers.
- **Tools** (`tools/`): `build.py` (one-command cross-compile for both MPC CPU families, plus
  native, with Docker support), `host-sim` (command-line host that behaves like the MPC, for
  testing on your computer), `validate.py`, `gen_ui.py` (scripted UI from `ui.json`),
  `package.py`, `mpc_remote.py` (install and manage plugins on an MPC over the network),
  `new_plugin.py`, `make_ui_kit.py` and `make_knob.py` (film-strip knobs, faders, switches).
- **UI**: the `ui.json` scripted UI system with pages, Q-Link mapping and a `ui-kit/` of
  unipolar/bipolar film-strip knobs, faders and switches in several colour themes.
- **Examples** (`examples/`): `SimpleSynth` (8-voice subtractive synth with presets),
  `StereoDelay` (tempo-synced effect) and `DrumSynth` (multi-output drum instrument).
- **Templates** for new instrument and effect projects, and JSON Schemas for `plugin.json` and
  `ui.json`.
- **Docs** (`docs/`): plugin folder format, host contract, building, install and test, DSP
  cookbook, UI guide and reference, presets, troubleshooting, FAQ and legal notes.
- **Agent skills** (`.claude/skills/`, `.agents/skills/`): new, dsp, ui, build, test, package,
  presets, deploy and troubleshoot, plus `AGENTS.md` / `CLAUDE.md`.


## StrattTrack 1.2.7 — hybrid valve voicing

- Refined the permanent valve coloration stage with a normalized 72/28 ECC83/12AX7-like and 6SN7-like triode curve blend, retaining unity small-signal gain and the same stage position.
- Added exact closed-form hybrid ADAA antiderivative plus five-point Gauss–Legendre handling for short intervals split at both nonlinear knees and zero.
- Added subtle 18 kHz filtering of the nonlinear residual only; retained the 3 Hz DC blocker, parameter IDs/order, state contract and MPC Sample Q-Link mapping.
- No new user parameter or UI control; DSP notes document equations, valve electrical references, assumptions and limitations.


## StrattTrack 1.3.0 — selectable Mono Compatibility

- Added Mono Compatibility Off/Auto/Full and an adjustable Auto correlation threshold to the OUTPUT page.
- Auto progressively reduces M/S Side below the selected negative-correlation threshold; Full removes Side immediately before the permanent valve stage. The protection is smoothed and preserves Mid.
- Appended the two new parameters after the existing 50 slots; retained prior parameter indices, factory-program values and MPC Sample mappings.


## StrattTrack 1.4.0 — fixed 16-band graphic EQ

Replaced the active four-band parametric EQ path and EQ-page controls with sixteen fixed-frequency stereo-linked graphic bands (20 Hz–20 kHz, ±12 dB, constant-Q bell filters). Existing EQ parameter slots remain inert at their original indices for saved-session/automation compatibility; sixteen gain-only parameters are appended. Minimum-phase IIR, 10 ms smoothing and 64-frame coefficient refresh avoid linear-phase latency and audio-thread allocation. Research and provenance: `plugins/StrattTrack/GRAPHIC-EQ-RESEARCH.md`.


## StrattTrack 1.9.9 — post-EQ dynamics detector

- Corrected the linked Gate/Compressor detector tap to use the live stereo samples after HP/LP, Cleansweep, Pultec and the 16-band graphic EQ.
- EQ and filter boosts/cuts now influence dynamics threshold decisions as expected by the documented serial signal flow.
- Added a regression contract for detector placement and the post-EQ signal source. No parameter IDs, preset values, host mappings or saved project state changed.


## StrattTrack 1.9.10 — graphic-EQ upper-band accuracy

- Aligned the graphic-EQ frequency clamp with its 0.49 × Fs availability and biquad-stability limit.
- The 20 kHz band now remains at 20 kHz at 44.1 kHz instead of being shifted down to 19.845 kHz.
- Added regression checks for the nominal upper-band centre and the Nyquist-margin contract. No parameter IDs or saved-state data changed.


## StrattTrack 1.9.11 — Out Pan mono-host consistency

- Applied the existing Out Pan balance gains before mono fold-down as well as stereo output.
- Fixed the case where a one-output host ignored Out Pan completely.
- Added regression checks for the mono output branch and balance transfer. No parameter/state contract changed.


## StrattTrack 1.9.12 — Pultec upper-band corner accuracy

- Extended the exact one-pole Pultec shelf-split design limit from 0.45 × Fs to 0.49 × Fs.
- Preserved the 20 kHz high-attenuation corner at 44.1 kHz while retaining the exact digital −3.0103 dB splitter response.
- Updated the independent sample-rate response checks. No parameter IDs, values, presets or saved state changed.
