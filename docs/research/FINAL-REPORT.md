# Final report — Digitalis heavy tier ported into Serein (FGO ACH)

> Scrubbed published copy (2026-12-15): absolute local paths genericized; raw evidence logs, AVD data, and game files are not included. Historical statements (e.g. uncommitted/push state at time of writing) describe the original writing date. Code for this research track: commits f6709a5, 88a0361, 401c6cd on branch `digitalis-opt` of Benthic-Systems/serein. See FORK.md.

**Verdict:** Heavy optimization of FGO **ACHIEVED** (tens of thousands of heavy regions engaged in a real battle) and the startup crash **FIXED** (MRS `dczid_el0` reverted in the deployed fixed build; fixed build launches clean). The underlying **DC ZVA correctness hole is also now closed in source**: the heavy decoder routes DC ZVA to the frontend bail instead of NOPing it, with a passing focused heavy-vs-interpreter differential (Section 10). **FPS A/B NOT RUN**; the stable-30 gate is **UNMET / UNMEASURED** for this iteration; **`AB_ALLOWED=NO`**. No stable-30 claim, and no gate, threshold, or floor was relaxed.

This is a concise summary. The detailed, citation-rich log of record is `PROTOTYPE-REPORT.md` in this directory; raw evidence is under `<workspace>/logs\` and `<workspace>/scripts\`.

---

## 1. Objective and gates (pre-registered)

**Objective:** bounded A/B trial to decide whether porting Digitalis's ARM64 heavy-optimizer tier into Serein (Android 11 x86_64 AVD; FGO JP `2.141.1`, versionCode `506`) produces a repeatable stable-30 frame result.

**Stable-30 gate (pre-registered, not relaxable):** marked-animation `frameReady` p90 <= 33.3 ms, confirmed across repeated marked animations (pooled anim median AND p90 <= 33.3 ms, with each window's p90 <= 33.3 ms). A single scout window is not a pass; neither is a translator-counter-only improvement. The earlier pairwise-min/max trial removed the counted fallbacks yet moved p90 by only +0.04 ms (`PAIRTEST-AB-REPORT.md`). No stable-30 claim is made unless the production-frame gate is actually met.

**Controlled A/B requirements** (`scripts/final-ab-plan.md`, preregistered, NOT EXECUTED): baseline `/root/knowngood-libs` vs candidate `/root/libs-fixed`, order baseline1 -> candidate1 -> baseline2 -> candidate2, reboot between arms, identical FGO build/data/props/tap sequence/sampler/analyzer, >= 500 valid intervals per window, and Decision Rule conditions 1-3 (all must hold; otherwise FAIL / NO-CLAIM).

## 2. Revisions

| Component | Revision | Source |
|---|---|---|
| Serein base | `62612eaf5d05a36b58cbf935fe97b0098b77d0e2` (2026-10-11 14:20:28 +0700) | github.com/niizam/serein (pristine at WSL `/root/serein`) |
| Digitalis implementation | `a9749e0ab28e3ca1825e8bfa848e4081888f328c` (branch `android16`) | github.com/DigitalisX64/platform_frameworks_libs_binary_translation |
| Digitalis entry/docs | `c7635d134925f0bd615b03385121e1d8af366094` (branch `android16`) | github.com/DigitalisX64/digitalis |
| This fork | branch `digitalis-opt`, **uncommitted** | `<this-fork-clone>` |

Serein is GPL-3.0; Digitalis files are Apache-2.0 (upstream headers preserved on every copied file).

## 3. What was implemented

Serein remains the base (Android 11 CMake/NDK device flavour, overlay installer, proxy libraries). Ported in: the ARM64 SSA-MachineIR frontend over a private AOSP-style ARM64 decoder (lite keeps Serein's own decoder), the vendored Digitalis x86_64/common backend, private genrules, and a two-gear runtime. Default is `lite` (pristine behavior preserved); fallback chain is `heavy -> lite -> interpreted`. Knobs: `BERBERIS_GEAR_THRESHOLD` = 1000 (`config::kGearSwitchThreshold`) and `BERBERIS_GEARUP_MIN_INSNS` = 20, with matching device props. The trampoline frame was fixed by routing the threshold callback through a Jcc tail branch instead of a direct `Call`.

New heavy SIMD/FP classes added post-prototype in `src/arm64/heavy_optimizer/frontend.cc`:

- Bit-exact FRECPE/FRSQRTE FP32 vector estimates (`.2S`/`.4S`) from the interpreter's exact `RecipEstimate9` / `RecipSqrtEstimate9` tables, with a normal-range fast path and `PseudoJump(kInterpret)` guards for NaN/Inf/zero/denormal. No x86 approximation on this path.
- FP32 pairwise `fmaxp` / `fminp` / `fmaxnmp` / `fminnmp` (`.2S`/`.4S`) via `EmitFpPairwiseMinMaxF32Packed`.
- Fixed a pre-existing SSA bug in `TestNaNMask`: test the result of `Gen<OrqRegReg>(low, high)`, not the original `low`, or lanes 2-3 were unguarded; also fixed a decoder-field mismatch (FP three-same ops pass `size = sz`).

`MRS dczid_el0` (materializing `arm64::kDczidEl0 = 4`) **was implemented but deliberately REVERTED** after bisect identified it as the startup-crash trigger (Section 6). FCVTZU `.2D` and the remaining MRS sysreg were deliberately deferred/left as known bail classes.

## 4. Host correctness

Earlier full-candidate source: build green at `-O2 -g`, 0 errors; literal `ctest` **40/40 PASS in both `lite` and `two-gear`** (`logs/final-ctest-lite.log`, `logs/final-ctest-two-gear.log`), including the forced-heavy newops test; forced-heavy differential **bit-exact** (all 17 shapes vs interpreter with heavy engaged; bails dropped 12 -> 4, the 4 intentional FP64 controls); `SHUFPS` present in emitted IR confirming the FP32 pairwise path ran; differential fuzz clean (`logs/final-fuzz.log`). This also closed the historical `arm64_guest_abi` segfault. (CRLF golden normalization and the earlier 38/39 gate-opt3 state are historical; pre-normalization literal `ctest` "Failed" rows were CRLF-only artifacts.)

**Fixed-source re-verification: PASS for all ARM64-relevant gates.** The fixed source (all edits except h3) was rebuilt from scratch in fresh WSL dirs (`/root/serein-fixed-host`, `/root/build-fixed-host`; clang config). After binaries finished building, literal `ctest` reached **40/40 PASS in both `lite` and `two-gear`** (`logs/fixed2b-*`; green clang/Ninja config, runner sha256 `3a044aa60a0f475a2c4ca2148301cd5c1c833fb432c0b26b16eb1b2d64053caf`). As-built it was 38/40 in each mode; the two remaining failures were unrelated riscv64 build-artifact issues, not code failures, and supplying the prebuilt riscv64 binaries from the byte-identical `/root/build-opt` tree (artifacts only, no source change) completed the 40/40 result: `smoke_riscv64_hello` (missing `bp_berberis_program_runner_riscv64`, caused by the known pre-existing `DivRiscV`/`RemRiscV` riscv64 intrinsics template errors) and `berberis_host_tests_known_good` (`Not Run`, target absent in this config). All ARM64 smokes, m3/qemu tests, `arm64_guest_abi` and `arm64_kernel_api` pass. The forced-heavy `smoke_arm64_fp_heavy_newops` passes **1/1** (`logs/fixed2-ctest-newops.log`) and the 5-class differential fuzz is **rc=0, clean** (`logs/fixed2-fuzz.log`). An earlier ctest run at 03:46 showed 28 failures only because it ran before binaries finished at 03:55 ("runner not found"); those results were discarded and re-run. A plain-GCC reconfigure attempt was abandoned because the project requires clang flags (`-Wmost`, `-Wover-aligned`).

## 5. Device investigation (chronological)

1. **Old prototype:** heavy tier engaged but bailed on every attempted region — **45/45 `heavy-bail`, 0 `Heavy optimizing`** — so execution stayed in lite. Controlled A/B **FAIL**: candidate anim p90 49.96–49.98 ms vs baseline 49.97–49.98 ms (~0 ms delta; gate is <= 33.3 ms). p90 ~49.97–49.98 ms.

2. **New candidate, first "0 heavy" reading — SUPERSEDED.** Traces `logs/heavy-newops.trace` (2,511 lines) and `heavy-newops2.trace` (3,602 lines) showed 0 translation lines of any kind. Later shown **uninformative**: tail-only logcat, wrong trace window, verbose flags off before pull; the crashing launches left zero lines in either trace. The controlled test below showed heavy ran extensively before the crash.

3. **Decisive controlled test** (`scripts/controlled-launch.sh`): same AVD `emulator-5556`, same FGO install/data, identical props (`two-gear`, `gear_threshold=200`, `gearup_min_insns=20`, `verbose-translation,print-translated-addrs`), reboot to a fresh `boot_id` between deployments, and only the matched 20-lib set changed. All 19 companion libs byte-identical; only `libberberis_arm64.so` differs. Known-good (`8ebd0090…`) launched **CLEAN** (6,743 then 9,667 lines from the fresh pid, 12 `heavy-bail`, 0 heavy); repeated as `knowngood2` (9,667 lines, 12 bails). Candidate (`8da1ddbe…`) **fatal SIGSEGV**. (A harness flaw mis-captured a background `JobInfoSchedulerService` as the pid; the real FGO main pid 7312 crashed.) Reliable full-logcat recheck (`scripts/reliable-launch-check.sh`, no `-t` tail): candidate main pid 11277, Berberis init 03:00:51.628, Fatal signal 11 at 03:00:53.757 in `UnityMain` with fault address `0xfffffffffffff8`; `fatal_count=1`; **2,547 `Heavy optimizing` lines from the FGO main pid (2,661 across both pids), `heavy_bail=0`** — confirming heavy engagement and superseding "0 heavy".

4. **Bisect** — four variants built from byte-exact known-good source with selected `frontend.cc` hunks (h1 `hwcap.h`, h2 tables, h3 MRS, h4/h5/h6 pairwise, h7 FRECPE/FRSQRTE, h8 `TestNaNMask`):

   | Variant | Hunks | Main hash prefix | Verdict | Heavy regions |
   |---|---|---|---|---:|
   | B | h4,h5,h6,h8 | `4f24df3edd380365` | CLEAN | 37,712 |
   | A | h1,h2,h3,h7 | `4ead386b9185df9f` | CRASH (pid 15877) | 2,655 |
   | A2 (reciprocals only) | h1,h2,h7 | `6bb27ea2aa17588c` | CLEAN | 37,622 |
   | A1 (MRS only) | h1,h3 | `d67c53c898172fb5` | CRASH (pid 28351) | 2,656 |

   Conclusion: A crashes while B is clean; A2 drops only h3 and is clean; A1 keeps only h1+h3 and still crashes; h1 alone is inert. **h3 (`MRS dczid_el0`) is the crash-causing edit**, confirmed to execute in early Unity init.

5. **Root cause.** The heavy decoder NOPs DC ZVA, a memory-writing instruction (`decoder.h:2464-2481`, before the fix in Section 10), while lite implements it with four 16-byte zero stores (`lite_translator_atomic.cc:341-362`). With h3 applied, the startup memset regions (`libc+0x44108`, `linker64+0x6ABC8`) compiled heavy, so the bulk-zero loop became a pointer advance with no stores and left buffers unzeroed. Guest Unity then dereferenced a TBI-tagged null at `libunity.so+0x1138178`, decoded as `297f2260 ldp w0,w8,[x19,#-0x8]` with `x19=0x1600000000000000` (tag clear -> null; fault address -8). The fatal `ldp` is not itself inside any heavy region; the guest supplies the tagged null. **Core mechanism: HIGH confidence. Exact affected Unity field: MEDIUM / speculative.** Minimal safe action — keep h3 reverted — was adopted.

## 6. Fixed build and engagement gate

Fixed build from byte-exact known-good source with hunks h1,h2,h4,h5,h6,h7,h8 — **every edit except h3** (`logs/fixed-source.diff` is exactly 7 hunks, `dczid_el0` absent):

- Main library sha256 `5a5fa4a9cb5b90db6a5090f0f3f3241bec86abd1adb49909457da3b21bcfa500`, **73,152,360 B**; 20 matched libs verified with `sha256sum -c`.
- `launch-variant.sh fixed /root/libs-fixed two-gear 200` re-verified the hash: **VERDICT=CLEAN**, `fatal_fgo_count=0`, **37,664 heavy regions** (`logs/launch-fixed.summary`).

**Engagement gate** (`verify-heavy-engagement.sh` / `analyze-engagement-trace.sh`): a harness bug was fixed — `berberis.tracing` is system-wide and 774 PIDs shared the trace, so the old "majority of lines from one PID" heuristic was invalid. Corrected rule: trace first line is the freshly launched PID, that PID has lines, and at least one `Heavy optimizing` line carries the fresh PID. Corrected battle trace (`logs/engage-fixed-battle-attack.summary`): **15,490,505 trace lines**, first/launched pid 617, **63,620 `Heavy optimizing` all from fresh pid 617**, **7 bails** (5x `insn=0x6ee1b800` FCVTZU `.2D` deferred; 2x `insn=0xd53b00e5` MRS reverted), `trace_fatal=0`, **ENGAGEMENT=PASS**, **`AB_ALLOWED=NO`**. These are engagement evidence only; no frame-time result is inferred.

## 7. A/B status

Preregistered at `scripts/final-ab-plan.md`, **NOT EXECUTED**. Gate repeated: marked-animation `frameReady` p90 <= 33.3 ms across repeated animations (each window p90 <= 33.3 ms, pooled median and p90 <= 33.3 ms, >= 500 intervals/window); otherwise FAIL / NO-CLAIM. **No stable-30 claim and no FPS numbers for this iteration.** It was not run because the engagement script intentionally prints `AB_ALLOWED=NO` and does not authorize timing; the preregistered A/B requires coordinated reboot/redeploy/relaunch of all four windows, which has not been performed (it would have interrupted the user's live FGO session). Host gates on the fixed source are complete and reported in Section 4; they do not themselves measure frame time.

## 8. Scope and compliance

External fork only; **no commits or pushes**. Serein GPL-3.0 and Digitalis Apache-2.0 notices preserved. Nothing under `<zero-sail-workspace>`, the original AVD, or the FGO client was changed. Lab environment only: WSL2/KVM, `-gpu host`, `GALLIUM_DRIVER=d3d12`; no WHPX/Windows, swiftshader, or other renderer between arms. No cheat, FPS hook, Frida, or anti-cheat bypass. `PROTOTYPE-REPORT.md` is the untouched detailed log; this report is documentation only.

## 9. Evidence index

- Detailed log of record: `docs/research/PROTOTYPE-REPORT.md`
- Preregistered A/B plan: `docs/research/frozen-ab-protocol.md`
- Host correctness (earlier full candidate): `logs\final-ctest-lite.log`, `logs\final-ctest-two-gear.log`, `logs\final-fuzz.log`; fixed-source re-verification `logs\fixed2b-*`; DC ZVA fix gate `logs\dczva-*` (Sections 4 and 10)
- Controlled test: `scripts\controlled-launch.sh`, `logs\controlled-knowngood*.log*`, `logs\controlled-candidate.log*`; full-logcat `scripts\reliable-launch-check.sh`, `logs\reliable-knowngood-reliable.log`, `logs\reliable-candidate-reliable.log`
- Bisect: `logs\bisect-patches\h1.patch`..`h8.patch`, `logs\launch-var{B,A,A2,A1}.*`, `logs\build-var*.log`
- Fixed build: `scripts\build-fixed.sh`, `logs\fixed-source.diff`, `logs\build-fixed-report.md`, `logs\libs-fixed-manifest-check.txt`, `logs\launch-fixed.summary`
- Engagement: `scripts\verify-heavy-engagement.sh`, `scripts\analyze-engagement-trace.sh`, `logs\engage-fixed-battle-now.summary`, `logs\engage-fixed-battle-attack.summary`
- Historical A/B context: `logs\ab-collation.md`, `PAIRTEST-AB-REPORT.md`, `<workspace>/RESULTS.md`

---

## 10. DC ZVA correctness fix and focused differential test (subsequent hardening)

**Problem (traced, not assumed).** The heavy tier uses a private decoder
(`src/arm64/heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h`).
Its SYS/cache block at lines 2464-2481 dispatched **only** `IC IVAU` to a
frontend handler; every other cache op — including `DC ZVA`, encoding
`0xd50b742x` (`op0=01, l=0, op1=0b011, CRn=0b0111, CRm=0b0100, op2=0b001`) —
fell through to `insn_consumer_->Nop()`. The heavy frontend's `Nop()` is an
empty body (`frontend.h:183`), so no IR, no bail, and no `success_ = false`
result. `heavy_optimize_region.cc:56-66` therefore continued past the
instruction and `runtime/translator.cc:200-212` installed the region as
`kHeavyOptimized` with the zeroing stores simply missing. This is the core of
the startup crash mechanism in Section 5: with h3 (`MRS dczid_el0`) present,
the memset regions compile heavy and their `DC ZVA` becomes a pointer advance.

**Semantics established from the existing implementation (not guessed).**
`kDcZvaBlockSize = 64` (`runtime_primitives/.../arm64/hwcap.h:30`), consistent
with `kDczidEl0 = 4` (`BS=4` ⇒ 64-byte block). Lite
(`lite_translator_atomic.cc:341-362`) applies TBI, rounds the guest address down
with `Andq(rdx, -64)`, and emits four 16-byte zero stores with a recovery point
before each. The interpreter (`interpreter_impl.h:402-416`) computes
`addr = reg & ~63`, probes the access, then `memset(addr, 0, 64)`. Neither
consults a runtime register value; the block size is a compile-time guest
constant. A faithful heavy lowering would have to reproduce precise fault
semantics that the existing MachineIR path does not express, so the smallest
**safe** fix was chosen: force the region to lite.

**Exact source changes (fork, uncommitted):**

| File | Change |
|---|---|
| `src/arm64/heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h` | In the `op0==01, l==0` SYS block, added a dedicated `DC ZVA` case (`op1=0b011, crn=0b0111, crm=0b0100, op2=0b001`) that calls `insn_consumer_->Undefined()` instead of the generic `Nop()`. This reuses the existing `SemanticsPlayer::Undefined()` → `HeavyOptimizerFrontend::Undefined()` → `ExitGeneratedCode(GetInsnAddr())` bail path (`frontend.cc:2706-2726`); a bailed region either falls to lite or installs, at most, a partial prefix ending at the bail PC so lite executes the DC ZVA. |
| `tests/smoke/dczva_selftest_arm64.c` (new) | Freestanding differential guest: fills a 64-byte-aligned 256-byte buffer with a nonzero pattern, issues `dc zva` on `&buf[96]` (32 bytes into the block at `buf+64`) in a 256-iteration loop so the two-gear runner gears up, then prints `block_nonzero`, `outside_nonzero` and an FNV-1a hash of the buffer. |
| `tests/smoke/dczva_selftest_arm64.expected` (new) | Interpreter-generated golden: `block_nonzero=0`, `outside_nonzero=192`, `hash=5d3ae457e8f2f335`. |
| `cmake/smoke_tests.cmake` | Registered `smoke_arm64_dczva_heavy` (forced threshold 1 / min 1) and `smoke_arm64_dczva_interp` (interpret-only), both compared to the same golden. qemu-user is deliberately **not** the oracle here: its DC ZVA block model diverges from Linux (it zeroed the whole test buffer), while the interpreter matches the architectural/lite semantics. |

**Focused differential result — heavy path vs interpreter (pass):**

| Runner | `block_nonzero` | `outside_nonzero` | hash | vs golden |
|---|---:|---:|---|---|
| Interpreter golden | 0 | 192 | `5d3ae457e8f2f335` | — |
| **Fixed, forced heavy** | 0 | 192 | `5d3ae457e8f2f335` | **identical** |
| Fixed, interpret-only | 0 | 192 | `5d3ae457e8f2f335` | identical |
| Unfixed, forced heavy (before) | **64** | 192 | `9c47a31862d80735` | differs — zeroing skipped |

Trace evidence (host, `BERBERIS_TRACING=2`,
`BERBERIS_FLAGS=verbose-translation,print-translated-addrs`, forced gear-up;
logs `logs\dczva-{before,after}-verbose-stderr.txt`):

| Build | `Heavy optimizing` regions | DC ZVA `heavy-bail` lines | Guest buffer |
|---|---:|---:|---|
| Before (unfixed, `/root/build-opt`) | 14 | **0** | not zeroed |
| After (fixed, `/root/build-dczva-fix`) | 12 (region at bail PC `0x4003b8` is 0 bytes) | **3**, all `insn=0xd50b7424 reason=unimplemented` | zeroed correctly |

So DC ZVA demonstrably **entered heavy before and is now forced out of heavy
code**; the same explicit bail is visible in the trace as with the deferred
FCVTZU `.2D` and the reverted MRS classes.

**Host correctness gates on the fixed source** (fresh WSL mirror of the live
working tree `/root/serein-dczva-fix`, clang/Ninja build `/root/build-dczva-fix`,
runner sha256 `64952d40d6badc1d4d755d2f948bb85bfe78c9567f10fe017dfea7040e8e8a08`):
literal `ctest` **42/42 PASS in both `lite` and `two-gear`** (`logs\dczva-ctest-lite.log`,
`logs\dczva-ctest-two-gear.log`; 40 prior tests + 2 new DC ZVA tests; the two
historical riscv64 build-artifact failures were resolved by supplying the
byte-identical prebuilt riscv64 binaries from `/root/build-opt`), focused DC ZVA
ctests **2/2 PASS** (`logs\dczva-ctest-focused.log`), forced-heavy newops
differential **1/1 PASS** (`logs\dczva-ctest-newops.log`), and 5-class differential
fuzz **rc=0, clean** (`logs\dczva-fuzz.log`).

**Scope and remaining work.** This is a source-tree correctness fix. It is
**not** a claim about the already-deployed `5a5fa4a9…` device library (that
build avoided the crash by reverting h3, not by fixing DC ZVA). The live
working tree still contains h3 (`MRS dczid_el0`) and all other existing
uncommitted changes — they were preserved, not reverted; with this fix, DC ZVA
is safe even if h3 is re-enabled. No device build, deploy, launch, FPS A/B, or
performance benchmark was run for this change. The preregistered A/B plan is
unchanged and remains **NOT EXECUTED**; a future A/B would need a library built
from the current source and its hash recorded per that plan's Section 1.
**No FPS improvement, stable-30 claim, or gate relaxation is made here.**
