# A/B collation: baseline vs candidate

> Scrubbed published copy (2026-12-15): absolute local paths genericized; raw evidence logs, AVD data, and game files are not included. Historical statements (e.g. uncommitted/push state at time of writing) describe the original writing date. Code for this research track: commits f6709a5, 88a0361, 401c6cd on branch `digitalis-opt` of Benthic-Systems/serein. See FORK.md.

Generated (UTC): 2026-12-14 13:03:00

Source (read-only): <workspace>/cand-ab/<label>/{hostbins.md,tail.md}

## Marked-animation pooled table

| label | animations | pooled n | pooled median (ms) | pooled p90 (ms) | pooled p99 (ms) | >50ms share | whole-window p90 (ms) |
|---|---|---|---|---|---|---|---|
| baseline1 | 1 | 727 | 33.33 | 50.12 | 146.91 | 12.9% | 49.97 |
| baseline2 | 1 | 754 | 33.33 | 50.01 | 150.00 | 11.1% | 49.84 |
| candidate1 | 1 | 814 | 33.33 | 50.00 | 110.93 | 10.2% | 33.57 |
| candidate2 | 1 | 783 | 33.33 | 50.02 | 133.32 | 11.1% | 49.64 |
| dry-demo (self-check) | 1 | 225 | 33.33 | 33.43 | 50.33 | 5.8% | 33.44 |

- animations = number of parsed ANIM rows in tail.md (multiple rows per window are pooled).
- pooled n = sum of per-animation n; pooled median/p90/p99 = median of per-animation
  median/p90/p99 values (p90 uses median-of-p90s, the analyzer's bootstrap aggregate).
- >50ms share = n-weighted mean of tail.md spike>50ms (hostbins gt50 when tail lacks it).
- whole-window p90 = WHOLE dedup p90 from hostbins.md.
- TBD = window dir or analyzer output missing/unparseable.

## Per-window detail (each window's p90 and n)

### baseline1
- dir: <workspace>/cand-ab/baseline1
- files: hostbins.md=yes, tail.md=yes
- animation source used: tail.ANIM
- tail.md ANIM rows (n / median / p90 / p99 / >50ms):
  - ANIM 1: n=727 median=33.33 p90=50.12 p99=146.91 >50ms=12.9%
- hostbins.md WINDOW rows (tag / n / p90 / >50ms):
  - WINDOW #1->#2: n=733 p90=50.14 >50ms=12.6%
- WHOLE dedup: n=2067 p90=49.97 median=33.33 p99=103.87 >50ms=9.5%
- POOLED: animations=1 n=727 median=33.33 p90=50.12 p99=146.91 >50ms=12.9%
- GATE window valid (n>=500): yes

### baseline2
- dir: <workspace>/cand-ab/baseline2
- files: hostbins.md=yes, tail.md=yes
- animation source used: tail.ANIM
- tail.md ANIM rows (n / median / p90 / p99 / >50ms):
  - ANIM 1: n=754 median=33.33 p90=50.01 p99=150.00 >50ms=11.1%
- hostbins.md WINDOW rows (tag / n / p90 / >50ms):
  - WINDOW #1->#2: n=747 p90=49.99 >50ms=9.4%
- WHOLE dedup: n=2132 p90=49.84 median=33.33 p99=66.77 >50ms=7.7%
- POOLED: animations=1 n=754 median=33.33 p90=50.01 p99=150.00 >50ms=11.1%
- GATE window valid (n>=500): yes

### candidate1
- dir: <workspace>/cand-ab/candidate1
- files: hostbins.md=yes, tail.md=yes
- animation source used: tail.ANIM
- tail.md ANIM rows (n / median / p90 / p99 / >50ms):
  - ANIM 1: n=814 median=33.33 p90=50.00 p99=110.93 >50ms=10.2%
- hostbins.md WINDOW rows (tag / n / p90 / >50ms):
  - WINDOW #1->#2: n=820 p90=49.96 >50ms=8.9%
- WHOLE dedup: n=2183 p90=33.57 median=33.33 p99=66.71 >50ms=6.4%
- POOLED: animations=1 n=814 median=33.33 p90=50.00 p99=110.93 >50ms=10.2%
- GATE window valid (n>=500): yes

### candidate2
- dir: <workspace>/cand-ab/candidate2
- files: hostbins.md=yes, tail.md=yes
- animation source used: tail.ANIM
- tail.md ANIM rows (n / median / p90 / p99 / >50ms):
  - ANIM 1: n=783 median=33.33 p90=50.02 p99=133.32 >50ms=11.1%
- hostbins.md WINDOW rows (tag / n / p90 / >50ms):
  - WINDOW #1->#2: n=788 p90=49.98 >50ms=9.5%
- WHOLE dedup: n=2130 p90=49.64 median=33.33 p99=66.68 >50ms=7.7%
- POOLED: animations=1 n=783 median=33.33 p90=50.02 p99=133.32 >50ms=11.1%
- GATE window valid (n>=500): yes

### dry-demo (self-check, NOT part of GATE)
- dir: <workspace>/logs/dry-wrap
- files: hostbins.md=yes, tail.md=yes
- animation source used: tail.ANIM
- tail.md ANIM rows (n / median / p90 / p99 / >50ms):
  - ANIM 1: n=225 median=33.33 p90=33.43 p99=50.33 >50ms=5.8%
- hostbins.md WINDOW rows (tag / n / p90 / >50ms):
  - WINDOW #1->#2: n=351 p90=33.44 >50ms=5.1%
- WHOLE dedup: n=351 p90=33.44 median=33.33 p99=50.33 >50ms=5.1%
- POOLED: animations=1 n=225 median=33.33 p90=33.43 p99=50.33 >50ms=5.8%
- GATE window valid (n>=500): no

## Baseline vs candidate deltas (candidate - baseline)

| comparison | baseline p90 | candidate p90 | delta p90 (ms) | baseline >50ms | candidate >50ms | delta >50ms |
|---|---|---|---|---|---|---|
| baseline1 -> candidate1 | 50.12 | 50.00 | -0.12 | 12.9% | 10.2% | -2.7% |
| baseline2 -> candidate2 | 50.01 | 50.02 | 0.01 | 11.1% | 11.1% | 0.0% |
| pooled baseline -> pooled candidate | 50.06 | 50.01 | -0.05 | 12.0% | 10.6% | -1.4% |

## GATE

Rule: PASS iff (valid candidate windows >= 2) AND (valid baseline windows >= 2) AND (each valid candidate window pooled n >= 500) AND (each valid candidate window pooled marked-animation p90 <= 33.3 ms). A window is valid iff both hostbins.md and tail.md exist, at least one ANIM row parses, and pooled n >= 500.

GATE verdict: FAIL
Reason(s): candidate p90 > 33.3: candidate1=50.00, candidate2=50.02.

Valid candidate windows: candidate1, candidate2
Valid baseline windows: baseline1, baseline2

## Rigor note

Counter-only / scout / counter-based results never count toward this GATE. Only
marked-animation frame latencies from the four capture windows (baseline1, baseline2,
candidate1, candidate2) are eligible. The dry-demo row is a parser self-check only.

