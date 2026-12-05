# StrattTrack — Open-MPC release, compatibility and validation handoff

Last reviewed: 2026-12-03  
Project branch: `feature/stratttrack`  
Upstream reference: https://github.com/open-mpc/mpc-vst-plugins/blob/main/catalog/README.md

This document adds the Open-MPC distribution and release-validation layer to StrattTrack's existing Akai SDK and DSP roadmap. It is a project handoff note: a future contributor should read this alongside the SDK documentation, the local build scripts, and `DSP-ROADMAP-2026.md`.

## 1. Authority and scope

- The **Akai SDK, the checked-in StrattTrack code, and the target device/firmware contract** remain authoritative for plugin ABI, VST2 wrapper behavior, parameter registration, skin format, Q-Link mapping, state/preset handling and device-specific compatibility.
- Open-MPC is a **complementary release engineering, packaging, catalog and validation reference**. Do not copy its installer, wrapper or manifest assumptions blindly over the Akai SDK project.
- Re-check the upstream Open-MPC docs and scripts at the time of each release; the catalog and supported MPC OS versions evolve.
- All implementation work for this project remains on `feature/stratttrack`. Do not merge to `main` without explicit user approval.

## 2. Open-MPC release workflow to adopt

For a distributable open-source release, the documented path is:

1. Build the actual device binary using the current, project-compatible toolchain.
2. Run the host-side port tests (Open-MPC's generic route is `tools/test_port.sh <port>/vst.json`, x86 with AddressSanitizer). StrattTrack may use its own test harness where the wrapper/engine is hand-written; retain equivalent memory-safety and deterministic regression coverage.
3. Preview and inspect every skin page, then verify plugin registration, controls, Q-Links, automation and state recall on the target.
4. Run the **device CPU benchmark** on real hardware. A PC benchmark is only a relative signal and is not evidence of device readiness.
5. Package using the current Open-MPC `tools/release.py` or compatible `vst-release.yml` workflow, then validate the exact ZIP using `tools/catalog_check.py <zip> --catalog` from the current upstream `main`.
6. Publish a GitHub Release with a stable semantic version/tag. Keep the release ZIP, tag, manifest and checksums mutually consistent.
7. Test the exact published artifact on hardware before recording a hardware-tested claim.

Important: a raw Akai SDK project-folder ZIP (for example containing `plugin.json`, `version.xml`, `VST/` and `Plugin Skins/`) is **not** the normal Open-MPC release ZIP. The catalog can convert a simple SDK ZIP when attached as `<Name>-<version>-mpc-sdk.zip` and no `asset_pattern` is set. For more complex packages (dependencies/requirements/conflicts) or Gen2-only builds, use the per-CPU release workflow instead. Do not assume SDK output is catalog-ready without validation.

Useful upstream references:
- Catalog contribution and release rules: https://github.com/open-mpc/mpc-vst-plugins/blob/main/catalog/README.md
- Release design: https://github.com/open-mpc/mpc-vst-plugins/blob/main/docs/RELEASING.md
- Manifest/catalog schema: https://github.com/open-mpc/mpc-vst-plugins/blob/main/docs/CATALOG_SPEC.md
- CPU benchmark: https://github.com/open-mpc/mpc-vst-plugins/blob/main/docs/BENCH.md
- Gen2 architecture: https://github.com/open-mpc/mpc-vst-plugins/blob/main/docs/GEN2.md
- Project overview/toolchain: https://github.com/open-mpc/mpc-vst-plugins/blob/main/README.md

## 3. Architectures and operating-system compatibility

- **armv7 / ARM32** is the relevant 32-bit target for AKAI Force and Gen1 MPC devices. This is the required hardware-validation target for a Force release.
- **aarch64 / ARM64** is a separate binary for Gen2 MPC devices; a 32-bit ARM binary cannot load in their 64-bit userland. Build and publish it only if StrattTrack explicitly targets those devices and the engine/toolchain supports it.
- When shipping both architectures, publish two ZIP assets from the same version/release, with the same plugin identity, VST UID, version and parameter compatibility value. Only architecture-specific binaries (and any truly architecture-specific runtime files) should differ.
- Open-MPC's current catalog checker accepts armv7 and aarch64 ELF binaries. Its documented GLIBC ceilings are up to 2.32 for MPC OS 2.x compatibility, up to 2.36 for armv7 on MPC OS 3.x, and up to 2.39 for aarch64 Gen2 (MPC OS 3.x). These are Open-MPC catalog/toolchain constraints, not a substitute for checking the exact Force firmware/SDK runtime.
- The portable plugin-folder layout is designed so the plugin and its assets remain together and can be installed in different Synths locations. Preserve StrattTrack's existing SDK-required folder layout unless an explicit migration is tested.
- Open-MPC's `plugin.json`/VST2 Plugins route is documented for MPC OS 3.10.1 and later. Do not infer that this registration path applies to every Force firmware; use the SDK and target firmware contract.

## 4. Identity, project compatibility and package integrity

Keep these identities stable across releases:
- StrattTrack's VST UID and plugin identity.
- Parameter IDs/order and meanings, factory preset compatibility and saved-project state.
- The Open-MPC catalog `id`, if/when a catalog entry is added.

Open-MPC's release manifest (`mpc-plugin.json`) records schema, catalog id, UID, name, version, architecture, GLIBC requirement, OS compatibility, source repository, SPDX license, CPU verdict, requirements and SHA-256 hashes. Its `param_compat` is the major version component: changing it signals that saved projects may no longer be compatible. Treat a parameter-layout change as a deliberate breaking migration, not a routine DSP improvement. Do not bump it for internal DSP changes that preserve parameter/state semantics.

The release ZIP has a canonical top-level folder and includes the manifest, installer/uninstaller, human-readable install notes and checksums. The validator checks paths, archive contents, architecture, manifest consistency and hashes. Use the exact current release tools/templates; if validation warns that installer scripts differ from the current template, rebuild with current tools rather than ignoring the warning.

## 5. CPU benchmark: how to interpret it

Open-MPC's device benchmark is valuable because it times the plugin's own audio-thread CPU use on the device, not just desktop throughput.

Documented default workload:
- 44.1 kHz, 128-frame blocks (about 2.902 ms per block).
- Idle, instrument voice/chord load (or noise input for effects), Q-Link parameter sweep and release-tail/denormal behavior; momentary triggers are measured separately.
- p99 and worst-block CPU time are expressed as a percentage of one block on one core.
- Runs at normal priority so the MPC audio scheduler retains priority. The bench supports Gen1 armhf and Gen2 aarch64 on the actual device.

Documented verdict thresholds:
- PASS: p99 ≤ 15% and worst block ≤ 50%.
- WARN: p99 ≤ 35% and worst block ≤ 80%; release notes should state the limitation.
- FAIL: above those thresholds; optimise before release.

Use `tools/bench.sh <device-so> <device-ip> -j` on hardware where this toolchain is available; `release.py --bench` can carry the result into release notes. The x86 local mode is for relative comparison only. The benchmark has known limitations for work performed by independent/background threads; observe actual device CPU while playing in those cases. Gen2 denormal behavior deserves explicit attention: ARM64 does not automatically flush denormals in the same way as armv7, so inspect FPCR.FZ / wrapper behavior and measure release tails and automation spikes.

**StrattTrack-specific extension:** Open-MPC's bench is a packaging/release CPU gate, not a complete DSP quality test. Keep our separate offline/CI tests for aliasing, ADAA reference error, intermodulation, transient behavior, frequency/phase response, retained Input L/R inversion, independent input/output pan, mono-bus fold-down, numerical stability, denormals and automation. Add target-device CPU runs at representative sample rates and variable host block sizes when feasible; do not claim those broader conditions are covered by the upstream default bench.

## 6. Hardware test evidence and trust tiers

Open-MPC's optional `tested.json` at the repository root records real device tests, e.g.:

```json
[
  {
    "id": "stratttrack",
    "version": "X.Y.Z",
    "device": "AKAI Force",
    "firmware": "<exact firmware version>",
    "date": "YYYY-MM-DD"
  }
]
```

Only add a record after testing the exact release/version on the named hardware and firmware. Do not infer a test from a successful cross-compile, emulator, CI run, another device, or an earlier release. If a dual-architecture release is published, test each generation separately; Gen2 test device names must explicitly include "Gen2" for the catalog's classification.

Catalog tiers are computed from evidence:
- **Listed:** release passes automatic checks but the newest stable release has no recorded hardware test.
- **Verified Gen1 / Verified Gen2:** newest stable release has a truthful `tested.json` record for that generation.
- **Experimental:** no stable release yet, or maintainers deliberately cap it as experimental.

These are catalog evidence labels, **not a security audit or a guarantee of audio quality**. The catalog does not claim that maintainers read or audit every plugin's source.

## 7. Catalog entry and publication constraints

If StrattTrack is ready and we choose to submit it:
- Add exactly one registry entry at `catalog/plugins/stratttrack.json` in the Open-MPC repository (not directly under `catalog/`).
- Include a stable id, public author name, repository, kind=effect, SPDX license, concise truthful summary, a supported style and lowercase tags. Use an optional screenshot pinned to a tag/commit and a native skin.
- Use the catalog's exact current schema and run `catalog_check.py --catalog` on every release asset before opening the one-file listing PR.
- Do not claim compatibility or testing that has not been demonstrated.
- Do not bundle third-party ROMs, firmware, copyrighted samples or other unlicensed content. Do not provide tools that fetch manufacturer's ROMs from unlicensed sources.
- Do not use AKAI, MPC or another manufacturer's logos/wordmarks or trademarked product artwork in the plugin name, skin or screenshot. Descriptive compatibility/modeling language may be used without implying endorsement; credit influences in the project README.
- If the project is not eligible for the catalog's open-source release route, do not try to bypass the policy; assess the separate "Other sources" listing rules instead.

Catalog versions/checksums are discovered from GitHub Releases; they are not manually typed into the registry. A stable release is required for a normal Listed/Verified release. A new plugin needs a reviewed PR once; later valid releases are discovered automatically.

## 8. StrattTrack release acceptance checklist

Before calling a release ready:

- [ ] Akai SDK build succeeds for the intended target(s); VST2 UID and plugin registration are correct.
- [ ] Host/CI tests pass, including StrattTrack DSP spectral/reference tests and memory-safety checks where supported.
- [ ] No allocation, locks, logging, filesystem/network I/O or unbounded work is introduced in the audio callback.
- [ ] Output remains finite and state bounded for silence, DC, NaN/Inf, denormals, overload, variable block sizes and fast automation.
- [ ] Parameter IDs, order, state recall, factory presets, project compatibility and Q-Link behavior are unchanged or deliberately migrated.
- [ ] Skin pages and controls are visually inspected; all controls, automation and Q-Links work.
- [ ] Exact target binary is tested on real AKAI Force hardware with firmware version recorded.
- [ ] CPU p99 and worst-block measurements are recorded on the target; no FAIL verdict. Any WARN is disclosed.
- [ ] Release package is generated from current scripts/templates and passes the current catalog validator if catalog distribution is intended.
- [ ] ZIP contents, SHA-256, release tag/version, manifest and install instructions agree.
- [ ] Install, load, play, save/reload project, uninstall and rollback/recovery are checked on device.
- [ ] `tested.json` is updated only after the above real-hardware test is complete.
- [ ] Work remains on `feature/stratttrack`; no merge to `main` without user approval.

## 9. Next steps for this project

1. Finish and inspect the current ADAA reference benchmark CI run; do not equate unit-test success with a complete device build or release.
2. Establish the real Force ARM32 CPU baseline with the Open-MPC-style device bench (or an equivalent verified benchmark if the toolchain is not yet integrated).
3. Only then change production DSP: follow the DSP roadmap's acceptance gates and retain before/after audio and CPU evidence.
4. Audit the current SDK build/release scripts against the current Open-MPC package format and validator. Identify gaps first; do not replace the build pipeline wholesale.
5. Produce a reproducible release ZIP and validate it. Do not submit a catalog PR until a stable release and the required evidence exist.
6. Obtain a real Force test of the exact candidate release before recording hardware verification or declaring it ready.

---
This is an engineering checklist and research handoff, not evidence that StrattTrack has already passed these release gates.
