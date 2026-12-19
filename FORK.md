# Benthic Systems fork of niizam/serein

This is **Benthic Systems' research fork** of
[niizam/serein](https://github.com/niizam/serein) (an ARM64-to-x86_64
NativeBridge built on Berberis), created for the ZEROSAIL project's
Part 1.5 "Serein" track: porting the Digitalis heavy optimizer into
Serein and measuring it under a frozen, preregistered A/B protocol
with FGO JP on Android 11.

## Where our work lives

- **`digitalis-opt` is our branch** (also this fork's default branch).
  Everything Benthic Systems changed is there. `main` simply mirrors
  upstream and is not developed here.
- Commits on top of upstream `62612ea`:
  - `f6709a5` adds the Digitalis code-generation backend (`third_party/digitalis_backend/`)
    plus the Berberis instruction-definition/wiring changes it needs.
  - `88a0361` adds heavy optimizer integration (`src/arm64/heavy_optimizer/`,
    lite translator and runtime wiring). DC ZVA is handled in the heavy
    frontend path instead of being silently NOPed.
  - `401c6cd` adds DC ZVA and heavy-FP smoke differential tests.
  - Follow-up `docs:` commits add this guide and `docs/research/`.

## Research archive

Scrubbed copies of the track's reports live in
[`docs/research/`](docs/research/README.md): the prototype log, the
final report, integration notes, and the frozen A/B protocol (AMENDED v2).

**Verdict, stated plainly:** the frozen A/B **failed its stable-30 gate**
(candidate pooled animation p90 ≈ 50.0 ms vs the 33.3 ms limit, flat vs
the 50.06 ms baseline pooled p90). The verdict was **GATE FAIL / NO-CLAIM**. This fork
is published for transparency and for the correctness work (notably the
DC ZVA semantics fix and its differential tests), not as a performance
claim. No threshold, floor, or gate was relaxed to reach that result.

## Licensing

- Serein itself: **GPL-3.0** (see `LICENSE`), unchanged by this fork.
- Digitalis-derived files (backend and heavy optimizer): **Apache-2.0**,
  original headers (AOSP 2023; utzcoz 2026) retained in-tree.

## Status and follow-on

Part 1.5 (Serein/Android 11) is **closed**. The follow-on Digitalis work continues as ZEROSAIL Part 2, an Android 17 emulator effort. It lives in [Benthic-Systems/ZEROSAIL](https://github.com/Benthic-Systems/ZEROSAIL).
Raw evidence (logcat captures, AVD data, game files) was never published
and is not in this repository. The DC ZVA regression-test slice (test
files plus CMake registration, no behavior change) is proposed upstream
in [niizam/serein#1](https://github.com/niizam/serein/pull/1) from branch
`dc-zva-smoke` (single commit on upstream `62612ea`); see
[`docs/research/dc-zva-upstream-slice.md`](docs/research/dc-zva-upstream-slice.md).
The heavy-tier fix and differential remain fork-only.
