# StrattTrack — DSP engineering roadmap 2026

This document records the research baseline and the acceptance gates for the next sound-quality iterations. It is intentionally conservative: a technique is not promoted into the live signal path until it demonstrates an audible or measurable improvement on the slowest supported MPC/Force ARM target.

## Current architecture (1.9.40)

StrattTrack already uses a low-latency, deterministic hybrid DSP design:

- Minimum-phase RBJ/bilinear IIR filters and Butterworth cascades; coefficient design uses double precision and stability checks.
- First-order antiderivative antialiasing (ADAA) for the rational Drive/Circuit nonlinearity, including a bounded adaptive quadrature path for simultaneous input/Drive movement.
- Independent channel histories for Console7, valve and Velvet colour; finite-value recovery and denormal flushing.
- 64-frame coefficient/control updates, smoothed automation, no allocation/locks/I/O in the audio callback.
- Stereo Mid/Side processing with covariance-bounded width expansion and dedicated mono-compatibility protection.
- Sample-rate-aware bypass for controls whose requested corner is outside the representable Nyquist region.

These are valuable foundations. The next step is not to stack expensive algorithms indiscriminately; it is to improve the nonlinear and dynamic stages under measured CPU and signal-quality budgets.

## Research developments worth tracking

### 1. Higher-quality nonlinear antialiasing

ADAA remains an unusually attractive fit for the FORCE: it suppresses aliasing without a high-rate audio buffer or a large oversampling FIR. Recent DAFx work explores antiderivative antialiasing for recurrent neural networks, showing that antiderivative methods can be extended beyond memoryless waveshapers. The relevant lesson is to evaluate antiderivative formulations against a high-rate reference, not to assume that oversampling is always superior.

Candidate work:
- Compare the current first-order ADAA against second-order/stateful ADAA and 2x/4x polyphase oversampling in isolated nonlinear stages.
- Measure folded non-harmonic energy, harmonic error, transient error, passband ripple, group delay and worst-case CPU.
- Test steady drive, fast drive automation, zero crossings, high-frequency tones, multitone and programme-like signals.
- Retain the current implementation unless a candidate materially improves alias energy and remains within the ARM budget.

Reference: Mikkonen & Werner, “Antiderivative Antialiasing for Recurrent Neural Networks”, DAFx 2025.

### 2. Sample-rate-independent virtual-analogue modelling

Recent DAFx research has addressed the fact that learned recurrent models can behave inconsistently when sample rate changes. Oversampling and delay/interpolation-based approaches can improve rate independence. Fourier Neural Operators are another emerging route for virtual-analogue models that must operate on unseen sample rates.

Candidate work:
- Keep any learned/circuit-emulation model sample-rate agnostic by design or explicitly validate and train each supported rate.
- Compare 44.1, 48, 88.2, 96 and 192 kHz response, aliasing and transient behaviour.
- Use small, fixed-topology models with bounded memory; no runtime model loading, heap allocation or unbounded inference.
- Treat neural inference as experimental on FORCE until worst-case deadline behaviour is demonstrated with all other DSP stages active.

References: Carson et al., “Sample Rate Independent Recurrent Neural Networks for Audio Effects Processing”, DAFx 2024; Massi et al., “Fourier Neural Operators for Sample-Rate-Independent Virtual Analog Modeling”, DAFx 2026.

### 3. Differentiable DSP and verified model export

A 2026 DAFx direction is compiling differentiable audio graphs into deployable real-time DSP, with equivalence checks and stability certificates. The practical takeaway for StrattTrack is a research workflow: use differentiable tools offline to fit parameters or compare a model, then export a small deterministic C++ implementation. Training frameworks and GPU runtimes do not belong in the MPC audio callback.

Reference: Franchino & Schlecht, “Compiling Differentiable Audio Graphs to Real-Time DSP”, DAFx 2026.

### 4. Dynamic equalization and perceptual control

Dynamic EQ is a mature professional technique: each band combines a frequency-selective signal with a detector, threshold, ratio/depth and attack/release behaviour. It can control resonances and harshness only when they occur, avoiding permanent tonal cuts. It is more useful than adding many static EQ bands, but it introduces detector tuning, stereo-linking and pumping risks.

Candidate work:
- Prototype a small number of independently tuned dynamic bands, not a dynamic processor on all 16 graphic bands.
- Provide selectable peak/RMS detection, bounded attack/release, range/depth, and optional external sidechain only if the MPC host contract supports it.
- Stereo-link detector energy by default to avoid image wander.
- Test sustained tones, bursts, vocals, drums, correlated stereo, anti-phase content and low-level noise.
- Level-match against the static path and test threshold chatter and gain-reduction recovery.

### 5. Standards-based loudness and true-peak measurement

Sample peak is not true peak: reconstructed continuous-time waveform peaks can exceed the largest stored sample. A true-peak meter uses oversampled reconstruction. ITU-R BS.1770-5 defines programme loudness and true-peak measurement; EBU R 128 defines broadcast loudness normalisation guidance (including its -23 LUFS programme target).

Candidate work:
- Add measurement/diagnostic facilities only where the host UI can display them clearly.
- Use a standards-conformant K-weighted loudness implementation and a validated oversampled true-peak estimate.
- Keep metering observational: do not silently normalise or limit the signal.
- Do not use the EBU -23 LUFS broadcast target as a universal music-mix target.

References: ITU-R BS.1770-5 (2023); EBU R 128 v5.0 (2023); EBU Tech 3343-2023.

## Proposed implementation order

1. **Nonlinear quality benchmark:** expand the existing ADAA spectrum test into a multi-frequency, multi-rate suite and establish a high-rate reference. This is the gate before changing the production saturator.
2. **ARM performance envelope:** record worst-case cost for the nonlinear stages at 8–384 kHz, variable blocks (32–512), rapid automation and stereo. Average CPU alone is insufficient.
3. **Dynamic EQ prototype:** implement as an isolated, opt-in module with a small band count; compare it with the current static EQ and linked compressor before exposing controls.
4. **Metering:** add true-peak and loudness diagnostics only after the UI/host contract and CPU budget are verified.
5. **Circuit-informed colour:** investigate wave-digital-filter or grey-box models for a specific stage (valve or transformer-like saturation), with component-derived constraints and measured reference curves. Do not market a curve fit as a circuit simulation.

## Release gates

Every production DSP change must satisfy all of the following:

- No heap allocation, mutex/condition-variable use, logging, filesystem/network I/O, or unbounded work in the audio callback.
- Correct operation for mono and stereo host buffers, variable frame counts and all supported sample rates.
- Finite output and bounded internal state for NaN/Inf, denormals, silence, DC, overload and rapid automation.
- No unexplained gain jump, DC offset, channel mismatch, image drift or mono-fold-down regression.
- Independent mathematical reference tests and spectral/transient tests; tests must fail on a deliberately broken implementation.
- Native, ARM32 and ARM64 build; host simulator tests; package validation.
- Parameter IDs/order, factory presets, state recall, MPC Sample knob mapping and existing projects remain compatible unless a migration is explicitly designed.
- CPU measured under worst-case conditions on the target hardware before claiming hardware readiness.

## Formula reference

- Digital angular frequency: `\\omega_0=2\\pi f_0/F_s`.
- Nyquist frequency: `f_N=F_s/2`.
- Decibels for amplitude ratio: `G_{dB}=20\\log_{10}|G|`.
- One-pole time constant: `\\alpha=e^{-1/(\\tau F_s)}`; use the corresponding update form consistently (`y[n]=\\alpha y[n-1]+(1-\\alpha)x[n]`).
- Mid/Side: `M=(L+R)/2,\\quad S=(L-R)/2`; reconstruction `L=M+S,\\ R=M-S`.
- Normalized stereo correlation: `\\rho=E[LR]/\\sqrt{E[L^2]E[R^2]}`, guarded for near-silence.
- A 64-frame control quantum lasts `64/F_s` seconds (1.333 ms at 48 kHz); it is not permission to exceed the host's callback deadline.

## Sources

- DAFx 2025 paper archive: https://www.dafx.de/paper-archive/2025/
- Mikkonen & Werner, DAFx 2025 ADAA/RNN paper: https://www.dafx.de/paper-archive/2025/DAFx25_paper_72.pdf
- Carson et al., DAFx 2024 sample-rate-independent RNN paper: https://www.dafx.de/paper-archive/search?author%5B%5D=Wright%2C+A.&p=1&s=newest&years%5B%5D=2024
- DAFx 2026 neural/DSP papers: https://www.dafx.de/paper-archive/search?q=neural&years%5B%5D=2026
- ADAC differentiable-to-real-time DSP paper listing: https://eurekamag.com/research/112/859/112859676.php
- ITU-R BS.1770-5: https://www.itu.int/rec/R-REC-BS.1770-5-202311-I
- EBU R 128 v5.0: https://tech.ebu.ch/fr/publications/r128
- EBU Tech 3343-2023: https://tech.ebu.ch/docs/tech/tech3343.pdf


## Release, hardware validation and Open-MPC handoff

The DSP roadmap is only one part of delivery. Before any release, also follow [OPEN-MPC-RELEASE-VALIDATION.md](OPEN-MPC-RELEASE-VALIDATION.md), which captures the complementary Open-MPC catalog/release workflow, ARM32/ARM64 and MPC OS constraints, package manifest/checksum rules, on-device CPU benchmark interpretation, hardware-test evidence, catalog tiers, branding/licensing constraints and a StrattTrack release checklist.

Authority order: the Akai SDK and actual target firmware remain authoritative for plugin ABI, registration, skin, Q-Links and device behavior. Open-MPC guidance is an additional distribution and validation layer; re-check its current scripts/specification before each release. The handoff document is intended to let a new contributor resume work without relying on chat history.

No Open-MPC catalog submission, release ZIP, or hardware verification is implied by adding this documentation. Those are separate acceptance gates.
