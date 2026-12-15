# Part 1.5 research archive (Serein track)

Scrubbed research reports from Benthic Systems' Part 1.5 (Serein) track:
the Digitalis heavy-optimizer port into Serein and its frozen A/B
measurement with FGO JP. Published 2026-12-15 with the
`Benthic-Systems/serein` fork; see [`FORK.md`](../../FORK.md) at the
repo root for what this fork is. Absolute local paths in the originals
were genericized (`<workspace>/`); raw evidence logs and AVD/game data
were never published.

| Document | What it is |
|---|---|
| [FINAL-REPORT.md](FINAL-REPORT.md) | Concise final report: objective/gates, implementation, host correctness, device investigation, DC ZVA fix (section 10). Start here. |
| [PROTOTYPE-REPORT.md](PROTOTYPE-REPORT.md) | The detailed chronological log of record: implementation, shims, build/test results, device measurement, blockers. |
| [INTEGRATION-NOTES.md](INTEGRATION-NOTES.md) | Pre-port integration plan: revisions, staged slices, interface gaps, verification gates, compatibility shims. |
| [frozen-ab-protocol.md](frozen-ab-protocol.md) | The preregistered frozen A/B protocol (AMENDED v2): controls, sample floors, gates, and decision rules, unchanged during the run. |
| [final-ab-plan.amendment-v1-2026-12-14.md](final-ab-plan.amendment-v1-2026-12-14.md) | Amendment v1: whole-region DC ZVA bail plan (built, launched clean, fresh battle engagement failed; superseded by v2). |
| [final-ab-plan.amendment-v2-2026-12-14.md](final-ab-plan.amendment-v2-2026-12-14.md) | Amendment v2: native DC ZVA lowering plan (the candidate that ran the frozen A/B). |
| [ab-collation-final.md](ab-collation-final.md) | Final A/B collation: per-window metrics and the section 4 gate evaluation (FAIL / NO-CLAIM). |
| [dc-zva-upstream-slice.md](dc-zva-upstream-slice.md) | Upstream regression-test-only slice for DC ZVA (test semantics, fork verification, PR link, interim-commit caveat). |

**Outcome in one line:** frozen A/B executed in full after all
preconditions passed — **GATE FAIL / NO-CLAIM** (candidate pooled
animation p90 ≈ 50.0 ms vs 33.3 ms limit; baseline pooled p90 50.06 ms;
flat). The DC ZVA correctness fix and its differential tests are the
durable technical result of this track. The follow-on Digitalis track
(ZEROSAIL Part 2, Android 17) lives in
[Benthic-Systems/ZEROSAIL](https://github.com/Benthic-Systems/ZEROSAIL).
