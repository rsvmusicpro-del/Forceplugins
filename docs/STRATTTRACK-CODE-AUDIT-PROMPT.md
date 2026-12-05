# StrattTrack: complete code-audit and correction prompt

Use this prompt from the repository root on the `feature/stratttrack` branch. Treat the checked-out source, `AGENTS.md`, AKAI SDK headers, build scripts, workflow files and published SDK documentation as the only authority; do not infer undocumented host behaviour.

## Mission

Act as a senior embedded-audio/DSP engineer and AKAI MPC/Force SDK integration reviewer. Perform a cold, evidence-based audit of the complete StrattTrack plugin, its UI/manifest, shared DSP dependencies, build/package path and tests. Identify defects, explain their impact, implement the smallest safe corrections, and add regression coverage.

## Mandatory audit sequence

1. **Establish scope and baseline**
   - Read `AGENTS.md`, StrattTrack README/DSP notes/changelog, SDK/build/install docs, workflow and all plugin source/header/UI/manifest files.
   - Record the exact branch, base commit, plugin version and existing CI state. Inspect the complete relevant history/diff; never assume prior work is correct merely because it was merged.
   - Map every parameter ID/index, default, preset slot, host automation flag, transient/readout field, Q-Link mapping and UI control to its DSP consumer.

2. **AKAI host/SDK contract**
   - Verify plugin metadata, entry point, ABI, channel counts, lifecycle callbacks, parameter/state serialization, preset lengths, UI schema, generated UI assets, folder layout and ARM binary names against the checked-in SDK and official documentation.
   - Check compatibility with supported MPC/Force OS and SDK versions. Do not silently change persistent parameter IDs, plugin UID, preset ordering or saved-state semantics.

3. **DSP and real-time safety**
   - Trace the entire sample path from input to output, including channel mapping, polarity/pan, M/S operations, filters, EQ, gate, compressor, nonlinear stages, mono protection and output gain.
   - Check equations, gain staging, transfer-function endpoints, cutoff/Q calculations, filter pole stability, ADAA antiderivatives, denormal handling, NaN/Inf recovery, parameter bounds, smoothing and state reset.
   - Inspect stereo linking, mono fold-down invariants, correlation confidence floors, attack/release behaviour, sample-rate boundaries, block-size independence and missing-channel/output handling.
   - Verify that the audio callback performs no allocation, locks, I/O, thread creation, host notification or unbounded work. Audit atomics and worker-thread lifecycle for races and teardown hazards.

4. **UI, telemetry and persistence**
   - Check every visible control maps to the intended parameter and every active parameter is reachable where required.
   - Verify read-only telemetry is non-automatable/transient, safely published and formatted without writing from the audio thread.
   - Check factory programs and backward compatibility against exact parameter count and order.

5. **Evidence-led findings and fixes**
   - For each finding record severity, exact file/line, trigger/reproduction, expected vs actual behaviour, root cause, minimal patch and regression test.
   - Distinguish confirmed defects from risks, design trade-offs and undocumented behaviour. Do not manufacture a defect to justify a patch.
   - Preserve licensing/attribution, public interfaces and existing sound where the design requires neutrality. Avoid unrelated refactors and speculative hardware emulation claims.
   - Add executable regression tests for each confirmed fix; static source assertions alone are not sufficient for numerical DSP behaviour when a compiled test is practical.

6. **Required verification**
   - Run all focused Python/C++ tests and UI/parameter contract checks.
   - Run `python tools/build.py plugins/StrattTrack` for native, ARM32 and ARM64, then `python tools/validate.py plugins/StrattTrack` and `python tools/package.py plugins/StrattTrack`.
   - Run the MPC host simulator on 8, 44.1, 48 and 96 kHz with 32, 128 and 512-frame blocks; inspect all warnings and failures, render the reference WAV and verify the packaged MPC folder.
   - Review the final diff and rerun affected tests after the last edit. Treat warnings as failures where the repository instructions require it.

## Completion/reporting rules

Never say a build, simulator, hardware test, commit, upload or release succeeded unless its actual result is available. Report exact commit and artifact locations, test commands and outcomes. Separate CI simulator evidence from physical MPC/Force hardware testing. Do not deploy to hardware, merge to `main`, publish a release or change unrelated branches without explicit instruction. If a required tool or test is unavailable, state that limitation and leave the work unverified rather than inventing a result.

## Cold-restart addendum (2026-11-30)

Before treating any prior PR, agent branch, commit message, CI badge or test report as proof, independently establish which exact source tree is being audited. Compare `feature/stratttrack` with `main` and inspect open PR heads that claim to target the feature branch. Do not copy a newer-looking branch wholesale: identify its merge base, ahead/behind counts, exact changed paths and conflict risk, then integrate only changes that belong to this plugin.

### Additional failure modes that must be exercised

- **Automation retargeting:** request several HP and LP order changes while the 10 ms one-pole crossfade is still active. Confirm the current old/new pair is not replaced mid-fade, the latest requested order wins after settling, and cutoff automation remains live throughout.
- **Transition invariants:** test 1st↔6th order changes, odd/even section activation, independent HP and LP transitions, rapid reversals, reset/prepare during an active transition, and both enabled and bypassed operation.
- **Audio continuity:** measure peak sample-to-sample discontinuity and output delta against a reference instance; do not rely only on source-text assertions or filter steady-state response.
- **Callback variability:** run the same automation schedule across 32-, 64-, 128- and 512-frame host callbacks and verify elapsed-time behavior rather than callback-count behavior.
- **State and host concurrency:** exercise project save/load, preset recall, transient meter publication, parameter changes during processing, worker wake/stop/destruction and host notification thread identity. Treat undocumented host thread guarantees as unknown until supported by checked-in SDK evidence.
- **Packaging integrity:** inspect the actual ZIP contents, both ARM shared libraries, generated touch skins, Q-Link mappings, plugin.json/version.xml identity and file permissions. A successful compiler exit alone is not a deployable plugin.

### Finding disposition

Maintain a finding ledger with: ID, severity, certainty (confirmed / suspected / design limitation), exact source location, triggering conditions, independent reproduction, audible/host impact, root cause, correction, regression test and verification evidence. A suspected issue is not a confirmed bug. Do not broaden the patch to unrelated shared framework files without a demonstrated StrattTrack impact and a repository-authorized review path.

### Final acceptance gate

The feature branch is the deliverable target. Confirm its post-integration head and rerun the complete workflow on that exact head. The evidence must include the final CI run URL and conclusion, all test/build/simulator/validation/package steps, artifact identifier and digest, plus an explicit statement that physical MPC/Force hardware was or was not tested. If post-integration CI has not run, report the build as pending; do not substitute a successful run from a different branch as proof of the feature-branch head.
