<!-- SPDX-License-Identifier: GPL-3.0-only -->
# Gravitone documentation

- **Play** — [Panel and sound design](GUIDE.md), [MIDI expression](MIDI-EXPRESSION.md), [parameters](PARAMS.md).
- **Build** — [Setup and verification](../README.md), [patch format](PATCH-FORMAT.md), [design goals](SPEC.md), [panel studies](design/ux-design/README.md).
- **Measure** — [Current budget](BUDGET.md), [historical measurements](benchmarks/history.md), [hardware checks](HARDWARE-TEST.md).
- **Maintain** — [Decisions](DECISIONS.md), [backlog](BACKLOG.md), [code provenance](COPIED-CODE.md), [licensing](../LICENSING.md).

Run historical profiles from the repository root with `PYTHONPATH=host:third_party/fm1-base/tools python3 host/benchmarks/profile_m8_trials.py`. Other profiles in that folder may require the corresponding diagnostic build or historical fixtures.
