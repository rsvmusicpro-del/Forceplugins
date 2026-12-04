# StrattTrack metering: True Peak and loudness

## Scope

StrattTrack's output page exposes two telemetry readouts:
- **True Peak (dBTP):** a 4x inter-sample peak estimate on the final post-output signal.
- **Loudness (LUFS):** integrated stereo loudness using BS.1770-style K-weighting and gating.

Both are transient, non-automatable parameters appended after the existing parameter list. They are excluded from saved project state and do not alter factory preset sound or the MPC Sample's six Knob FX assignments.

## True Peak

The meter uses a 12-tap Blackman-windowed sinc interpolator with three inter-sample phases per interval (the fourth phase coincides with a sample already measured). This estimates the reconstructed waveform at 4x the sample rate. The estimator has a 5.5-sample display delay, but **does not delay or modify the audio path**. The meter reports the maximum within each UI polling interval; the UI worker applies a slow peak-hold decay.

This is an engineering 4x estimate, not a claim of laboratory conformance to every implementation detail of ITU-R BS.1770. The regression test compares it with a dense 32x analytic reference for a deterministic near-Nyquist sine whose inter-sample peak exceeds its sample peak.

## Loudness

The meter applies two K-weighting sections per channel:
1. the BS.1770 high-frequency shelf (approximately +4 dB above 1.68 kHz);
2. the RLB high-pass (approximately 38.1 Hz).

It accumulates stereo weighted energy into 100 ms blocks, forms 400 ms momentary windows with 75% overlap and 3 s short-term windows, then computes integrated loudness using the -70 LUFS absolute gate and -10 LU relative gate. A fixed 941-bin histogram bounds memory and avoids allocation. The integrated readout is updated at the 100 ms block cadence and formatted on the existing non-audio meter thread.

At 48 kHz the K-weighting stages use the tabulated ITU-R BS.1770-4 coefficients verbatim; other supported rates remap the same analog prototypes through the bilinear transform. The 997 Hz, -20 dBFS stereo calibration is regression-tested across 44.1, 48, 96 and 192 kHz. The sample loop performs only fixed biquad arithmetic, a small fixed polyphase FIR, and energy accumulation. Logarithms and histogram gating run on the existing meter worker as it consumes 100 ms blocks; the audio callback performs no logarithms or histogram scans. No allocation, locks, I/O or host notification is performed in the audio callback.

## Valve supply-sag approximation

The fixed Valve stage now includes a small residual-only supply-memory term. A smoothed programme-level envelope charges with an 18 ms attack and recovers with a 180 ms release. It reduces only the generated nonlinear harmonic residual; the clean programme path remains untouched. This is a low-cost behavioral approximation inspired by output-stage supply sag, **not** a SPICE model, a measured circuit clone or a claim of exact tube hardware identity.

Its coefficients are calculated in prepare(). Tests cover clean-path transparency, residual-only operation, sustained-level compression, recovery, numerical finiteness and channel-state isolation.

## Validation and limitations

CI covers native, ARM32 and ARM64 compilation, host simulation, ASan/UBSan, Tape spectral comparison, True Peak against a 32x reference, integrated loudness on a calibrated sine, and Valve sag/recovery. The meter's real CPU cost still needs measurement on the target AKAI Force/MPC hardware; desktop timing is not a hardware benchmark. No physical device or listening test is implied by these host-side tests.
