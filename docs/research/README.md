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

**Outcome in one line:** frozen A/B executed in full after all
preconditions passed — **GATE FAIL / NO-CLAIM** (candidate pooled
animation p90 ≈ 50.0 ms vs 33.3 ms limit; baseline pooled p90 50.06 ms;
flat). The DC ZVA correctness fix and its differential tests are the
durable technical result of this track. The follow-on Digitalis track
(ZEROSAIL Part 2, Android 17) lives in
[Benthic-Systems/ZEROSAIL](https://github.com/Benthic-Systems/ZEROSAIL).
