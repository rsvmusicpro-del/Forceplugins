# Forceplugins autonomous development architecture

**Operating mode:** supervised autonomy  
**Coverage:** every current and future plugin in `plugins/`  
**Human authority:** the repository owner retains merge, release and hardware-install decisions.

## 1. System overview

```text
User idea
  |
  v
GitHub Issue (Plugin idea template)
  |
  v
Copilot coding agent / Forceplugins Builder profile
  |-- reads root policy and applicable instructions
  |-- studies SDK docs, framework headers, schemas, skills, examples and tests
  |-- inventories affected plugins and contracts
  |-- writes plan, references, acceptance criteria and risk assessment
  |-- implements on agent/forceplugins-* branch
  |-- runs tests, builds, host simulation, validation and packaging
  |-- repairs failures and records evidence
  v
Pull Request (draft until implementation and checks are ready)
  |
  v
GitHub Actions + independent human review
  |-- DSP / audio behavior
  |-- SDK / ABI / compatibility
  |-- QA / build / packaging
  |-- security / workflow permissions
  v
Human approval and merge
  |
  v
Separate explicit authorization for release or hardware installation
```

Dependabot is a separate maintenance service for dependency and GitHub Actions updates. It is not the coding agent and cannot implement feature ideas.

## 2. Source-of-truth and reference hierarchy

**The SDK and the project's own references are the agent's guide. General model knowledge is secondary and cannot be used to invent or assume an interface.**

At the start of every task, the agent must consult the applicable sources:

| Reference | What it governs |
|---|---|
| `AGENTS.md` and applicable `.github/*instructions*` | Project workflow, safety boundaries, identity rules and required procedures |
| `docs/host-contract.md`, `docs/supported-devices.md`, `docs/plugin-folder-format.md` | Host behavior, device capabilities and deliverable structure |
| Relevant `docs/*.md` pages listed in `AGENTS.md` | DSP, UI, build, install, presets, resources, legal and troubleshooting guidance |
| `framework/mpc_plugin.h`, ABI/DSP/resource headers and other `framework/` declarations | Actual SDK APIs, types, callbacks, ABI and DSP/resource interfaces |
| `schemas/` | Machine-readable accepted formats, including UI schema |
| `.agents/skills/mpc-plugin-*/` (or documented `.claude/skills/` equivalent) | Task-specific procedures and validation commands |
| `examples/`, templates and existing plugins | Working usage patterns and project conventions |
| Tests and GitHub Actions workflows | Executable expectations and regression/validation coverage |

### Conflict resolution

- Follow root safety and compatibility rules; do not override them with a task prompt or general model knowledge.
- Use host-contract and format documentation to understand intended behavior, and verify callable APIs/structures against current public framework headers and schemas.
- Skills describe workflow; examples are precedents, not permission to violate the contract.
- If documentation, headers, examples or tests conflict, inspect all relevant evidence and report exact file paths, symbols and conflicting statements. Do not guess, silently redefine the SDK, or weaken tests. Ask the maintainer when the discrepancy affects behavior, compatibility, security or device support.
- Verify every SDK symbol, callback, struct member, UI field, build flag and device capability against the current repository revision before using it.

### Evidence required in each implementation PR

List the key references actually consulted: document paths/sections, header paths/symbols, schema files, skill paths, example plugin(s), and tests/workflows. Explain any deviations from documented patterns. Never claim to have consulted a source that was not inspected.

## 3. Intake and task contract

Create an issue with the **Plugin idea** template. The agent must convert it into:
- observable behavior and acceptance criteria;
- affected plugin(s), framework/tooling surfaces and files;
- compatibility invariants and non-goals;
- tests required and risks;
- relevant SDK/reference reading list;
- unresolved questions that materially affect the sound, UI, plugin identity, compatibility or licence.

If manufacturer identity is needed for a new plugin and the user has not supplied it, follow the mandatory question in `AGENTS.md`; do not invent a vendor.

## 4. Agent execution

Use GitHub Copilot coding agent (or another explicitly authorized coding agent) with the repository's **Forceplugins Builder** custom agent profile. Assign/mention the coding agent on the issue after the repository owner has enabled Copilot coding agent for this repository.

The agent:
1. reads root and path-specific instructions and identifies applicable technical references;
2. inspects current code, plugin inventory, tests and workflows;
3. verifies relevant interfaces against docs, headers and schemas;
4. creates a short-lived task branch;
5. implements one coherent slice at a time, with one writer per file/interface;
6. runs focused tests and all relevant project checks;
7. fixes failures and reruns the affected checks;
8. opens a PR with reference paths, evidence, limitations and the originating issue.

Do not use a generic workflow with a privileged token to execute arbitrary issue text. The coding agent should run in GitHub's supported agent environment with least-privilege repository access.

## 5. Proactive bug detection

Bug detection is part of every autonomous task, not a separate optional feature. The agent should review the affected code before editing and inspect changed paths again before opening the PR. A dedicated audit request triggers a systematic review of the requested scope.

### Defect classes to inspect

- **SDK/host contract:** callback lifecycle, ABI and struct layout, resource ownership, device capability assumptions and invalid host interactions.
- **DSP/audio:** out-of-bounds access, incorrect buffer/channel handling, sample-rate/block-size edge cases, unstable or discontinuous processing, clipping, denormal/NaN/Inf propagation, parameter range errors and state corruption.
- **Real-time safety:** allocation, locking, logging, I/O or blocking work in the audio callback.
- **Memory and concurrency:** leaks, use-after-free, uninitialized state, stale pointers, data races and unsafe UI/audio parameter exchange.
- **UI and compatibility:** schema violations, parameter ID/range/default mismatches, automation mapping errors, invalid preset serialization and broken state migration.
- **Build/package and security:** architecture-specific failures, missing resources, wrong package paths, unsafe input parsing, path traversal, secret exposure and excessive workflow permissions.

### Bug finding standard

For every finding, report:
- severity: critical / high / medium / low;
- confidence: confirmed / probable / possible;
- affected file and line or symbol;
- trigger/reproduction steps and user/device impact;
- supporting evidence (test, sanitizer, compiler diagnostic, simulator output or source-level proof);
- recommended fix and regression test.

Do not label style preferences, speculative concerns or missing tests as confirmed bugs. Fix confirmed, in-scope defects when the correction is safe and supported by the SDK references. For unrelated, broad, risky, ABI-changing or uncertain changes, report separately and ask before expanding scope. Security-sensitive findings must be handled through GitHub's private vulnerability reporting process where available, not disclosed in a public issue.

Every PR must include a **Bug review** section stating what was inspected, findings or no findings within scope, severity/confidence, tests/reproduction evidence, fixes and remaining risks. "No bugs found" only applies to the inspected scope; never claim the whole repository is bug-free.

## 6. Validation contract

The root `AGENTS.md` and the plugin's own workflow define the required checks. Depending on the affected plugin, the PR evidence should include:
- native, ARM32 and ARM64 build;
- UI generation and schema/contract validation;
- DSP/unit/regression tests;
- host simulator at representative sample rates and block sizes;
- deployable-folder validation;
- package generation and package-integrity checks.

For StrattTrack, also follow the full command matrix in `.github/copilot-instructions.md` and `.github/workflows/stratttrack.yml`. For StrattPultek, follow its contract, DSP, simulator and packaging checks in the existing validation workflow. A new plugin must add an appropriate CI workflow/test contract before it is treated as supported. A green unrelated workflow is not evidence that the changed plugin passed.

CI must run for the PR's actual base branch. Review existing workflow branch filters when adding a plugin or changing integration strategy; do not assume a workflow configured only for `main` will run on a feature-branch PR.

## 7. Supervised approval gates

| Action | Agent may do it? |
|---|---|
| Explore repository, plan and implement | Yes |
| Run tests/builds and fix failures | Yes |
| Commit to its task branch | Yes |
| Open/update a PR and summarize artifacts | Yes |
| Request independent review | Yes |
| Approve its own PR | No |
| Merge any PR | No |
| Push to `main` or integration branch | No |
| Change secrets, repository permissions or branch protections | No |
| Publish a release or distribute publicly | No |
| Install/update/remove on MPC or MPC Sample | No |
| Reboot hardware or modify firmware/system files | No |

A clean CI run is evidence, not approval to merge or deploy.

## 8. Required PR report

Every agent PR should include:
- user idea and acceptance criteria;
- **Bug review**: inspected scope, confirmed/suspected findings, severity/confidence, reproduction evidence, regression tests and unresolved risks;
- design and files changed;
- plugins/devices affected;
- **references consulted** (docs, SDK headers/symbols, schemas, skills, examples, tests/workflows);
- UID, parameter, preset/state and ABI compatibility analysis;
- DSP real-time and CPU considerations;
- exact test/build/simulation/validation/package commands and outcomes;
- links to CI runs and generated artifacts;
- known limitations and checks not run;
- confirmation that no release or hardware deployment was performed.

## 9. Repository owner setup checklist

Complete these settings in GitHub's repository settings/UI:
1. Enable GitHub Copilot coding agent for the repository/account and confirm the repository is eligible.
2. Ensure the agent can create branches and pull requests with the minimum required repository permissions.
3. Require pull requests for integration branches; require relevant status checks and at least one independent human approval. Disable bypass for the agent identity where GitHub settings permit.
4. Protect `main` and integration branches from direct pushes and force pushes.
5. Keep Actions permissions read-only by default; grant write permissions only to a workflow that demonstrably needs them.
6. Store no hardware deployment credentials in the coding agent environment. Prefer no deployment secrets at all.
7. Confirm PR workflows run on the intended integration base branch for every plugin.
8. Enable the **Plugin idea** issue form and use the **Forceplugins Builder** custom agent profile when assigning an idea.

These repository settings are intentionally not changed by an agent: they affect account/repository security and require an owner decision.

## 10. Current limitations and next evolution

- Dependabot continues weekly updates for GitHub Actions and the Docker build image; it does not perform feature development.
- Existing plugin CI workflows are specialized. When a new plugin is introduced, add its own contract/DSP tests and ensure its workflow runs on the chosen integration branch.
- Copilot coding agent availability and custom-agent support depend on the repository's GitHub plan, organization policy and enabled features. If unavailable, the issue template and written agent contract remain usable with a manually launched authorized coding agent.
- Hardware validation remains manual and owner-controlled. Host simulation cannot prove behavior on every physical MPC/Force model.
