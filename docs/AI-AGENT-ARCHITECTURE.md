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
  |-- reads AGENTS.md + repository instructions + relevant MPC skills
  |-- inventories affected plugins and contracts
  |-- writes plan, acceptance criteria and risk assessment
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

## 2. Intake and task contract

Create an issue with the **Plugin idea** template. The agent must convert it into:
- observable behavior and acceptance criteria;
- affected plugin(s), framework/tooling surfaces and files;
- compatibility invariants and non-goals;
- tests required and risks;
- unresolved questions that materially affect the sound, UI, plugin identity, compatibility or licence.

If manufacturer identity is needed for a new plugin and the user has not supplied it, follow the mandatory question in `AGENTS.md`; do not invent a vendor.

## 3. Agent execution

Use GitHub Copilot coding agent (or another explicitly authorized coding agent) with the repository's **Forceplugins Builder** custom agent profile. Assign/mention the coding agent on the issue after the repository owner has enabled Copilot coding agent for this repository.

The agent:
1. reads root and path-specific instructions plus the relevant `mpc-plugin-*` skill;
2. inspects current code, plugin inventory, tests and workflows;
3. creates a short-lived task branch;
4. implements one coherent slice at a time, with one writer per file/interface;
5. runs focused tests and all relevant project checks;
6. fixes failures and reruns the affected checks;
7. opens a PR with evidence, limitations and the originating issue.

Do not use a generic workflow with a privileged token to execute arbitrary issue text. The coding agent should run in GitHub's supported agent environment with least-privilege repository access.

## 4. Validation contract

The root `AGENTS.md` and the plugin's own workflow define the required checks. Depending on the affected plugin, the PR evidence should include:
- native, ARM32 and ARM64 build;
- UI generation and schema/contract validation;
- DSP/unit/regression tests;
- host simulator at representative sample rates and block sizes;
- deployable-folder validation;
- package generation and package-integrity checks.

For StrattTrack, also follow the full command matrix in `.github/copilot-instructions.md` and `.github/workflows/stratttrack.yml`. For StrattPultek, follow its contract, DSP, simulator and packaging checks in the existing validation workflow. A new plugin must add an appropriate CI workflow/test contract before it is treated as supported. A green unrelated workflow is not evidence that the changed plugin passed.

CI must run for the PR's actual base branch. Review existing workflow branch filters when adding a plugin or changing integration strategy; do not assume a workflow configured only for `main` will run on a feature-branch PR.

## 5. Supervised approval gates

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

## 6. Required PR report

Every agent PR should include:
- user idea and acceptance criteria;
- design and files changed;
- plugins/devices affected;
- UID, parameter, preset/state and ABI compatibility analysis;
- DSP real-time and CPU considerations;
- exact test/build/simulation/validation/package commands and outcomes;
- links to CI runs and generated artifacts;
- known limitations and checks not run;
- confirmation that no release or hardware deployment was performed.

## 7. Repository owner setup checklist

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

## 8. Current limitations and next evolution

- Dependabot continues weekly updates for GitHub Actions and the Docker build image; it does not perform feature development.
- Existing plugin CI workflows are specialized. When a new plugin is introduced, add its own contract/DSP tests and ensure its workflow runs on the chosen integration branch.
- Copilot coding agent availability and custom-agent support depend on the repository's GitHub plan, organization policy and enabled features. If unavailable, the issue template and written agent contract remain usable with a manually launched authorized coding agent.
- Hardware validation remains manual and owner-controlled. Host simulation cannot prove behavior on every physical MPC/Force model.
