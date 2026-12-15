# Digitalis heavy tier into Serein: prototype report

> Scrubbed published copy (2026-12-15): absolute local paths genericized; raw evidence logs, AVD data, and game files are not included. Historical statements (e.g. uncommitted/push state at time of writing) describe the original writing date. Code for this research track: commits f6709a5, 88a0361, 401c6cd on branch `digitalis-opt` of Benthic-Systems/serein. See FORK.md.

## Objective and gate definition

**Objective:** bounded A/B trial to decide whether porting Digitalis's ARM64
heavy-optimizer tier into Serein (Android 11 x86_64 AVD; FGO JP `2.141.1`,
versionCode `506`) produces a repeatable stable-30 frame result. Code,
revision and correctness claims are grounded in `INTEGRATION-NOTES.md`, the
on-disk fork diff and the logs under `<workspace>/logs\`; measurement
results remain pending/TBD. External fork only: no commits, no pushes,
nothing under `<zero-sail-workspace>`, `/root/serein`, or `/root/serein-opt`
touched by this report.

**Stable-30 gate (pre-registered, not relaxable):** marked-animation
`frameReady` p90 <= 33.3 ms, confirmed across repeated marked animations
(pooled anim median AND p90 <= 33.3 ms, with each window's p90 <= 33.3 ms).
A single scout window is not a pass, and neither is a translator-counter-only
improvement: the earlier pairwise-min/max trial removed the counted
`interp`/`call`/`slow` fallbacks yet moved FGO p90 by only +0.04 ms
(`PAIRTEST-AB-REPORT.md`). No stable-30 claim is made unless the
production-frame gate is actually met.

Verdict: **NO IMPROVEMENT — stable-30 gate NOT MET.** Candidate marked-animation p90 49.96–49.98 ms vs baseline 49.97–49.98 ms (delta within ±0.02 ms). Heavy tier engaged but bailed on every attempted region (45/45 `heavy-bail`, 0 `Heavy optimizing`), so execution remained in lite. No stable-30 claim.

## Exact revisions

| Component | Revision | Source |
|---|---|---|
| Serein base | `62612eaf5d05a36b58cbf935fe97b0098b77d0e2` (2026-10-11 14:20:28 +0700) | github.com/niizam/serein (also pristine at WSL `/root/serein`) |
| Digitalis implementation | `a9749e0ab28e3ca1825e8bfa848e4081888f328c` (branch `android16`) | github.com/DigitalisX64/platform_frameworks_libs_binary_translation |
| Digitalis entry/docs | `c7635d134925f0bd615b03385121e1d8af366094` (branch `android16`) | github.com/DigitalisX64/digitalis |

Local clones: this fork (Serein) at `<this-fork-clone>`
(branch `digitalis-opt`, uncommitted), Digitalis upstream at
`<workspace>/digitalis-upstream`. Serein is GPL-3.0; Digitalis files are
Apache-2.0 (upstream headers preserved on every copied file).

## What was implemented

**Summary (facts to note):** Serein stays the base (Android 11 CMake/NDK
device flavour, overlay installer, proxy libraries); ported in are the ARM64
SSA-MachineIR frontend, the vendored Digitalis x86_64/common backend, a
private AOSP-style ARM64 decoder overlay (lite keeps Serein's own decoder),
the private genrules, and a two-gear runtime. Default is `lite` (pristine
behavior preserved); fallback is `heavy -> lite -> interpreted`. Knobs:
`BERBERIS_GEAR_THRESHOLD` = 1000 (`config::kGearSwitchThreshold`) and
`BERBERIS_GEARUP_MIN_INSNS` = 20, with matching device props. The trampoline
frame was fixed by routing the threshold callback through a Jcc tail branch
instead of a direct `Call`. For device, a generated `intrinsics.h` is vendored
into the include tree and the host-only generator (`bb_gen_digitalis_intrinsics`
/ `gen_text_asm_intrinsics.cc`) is kept out of the NDK build under
`if(NOT ANDROID)` in CMake; `device-cmake-patch-plan.txt` gives the exact
placement and the residual requirement to vendor the flat
`berberis/intrinsics/intrinsics.h` before the device build.

Keep Serein as the base (its Android 11 CMake/NDK device flavour, overlay
installer, and proxy libraries) and port Digitalis's ARM64 heavy-optimizer
tier in, with Serein's lite tier preserved as the selectable fallback.

### Heavy tier architecture

- Frontend (SSA MachineIR): `src/arm64/heavy_optimizer/frontend.{h,cc}`
  (about 835 KB, single TU) implements the AOSP `SemanticsListener` interface
  on a private AOSP-style ARM64 decoder
  (`decoder_include/berberis/decoder/arm64/{decoder.h,semantics_player.h}`), so
  lite keeps Serein's own decoder untouched. It lowers guest blocks into
  Digitalis's SSA MachineIR and emits machine code through the vendored
  x86_64 backend slice in `third_party/digitalis_backend/`.
- Two-gear counter + gear-up: first-gear lite regions carry an entry counter
  (`LiteTranslateParams` / `SetEntryCounter`). On threshold the formerly fatal
  `berberis_HandleLiteCounterThresholdReached` calls
  `TranslateRegion(..., gear_up=true)`, which locks with
  `LockForGearUpTranslation` and tries `HeavyOptimizeRegion`. A successful
  install is `GuestCodeEntry::Kind::kHeavyOptimized`.
- Backend passes: the heavy target links Digitalis's x86_64/common MachineIR
  passes (liveness, reg alloc, loop guest-context optimizers, insn folding,
  VEX/LEA rewrites), generated from its own `lir_instructions.json` instead of
  the older vendored snapshot.

### Tier selection

- Env `BERBERIS_TRANSLATION_MODE` / device prop
  `debug.berberis.translation_mode`: `interpret-only`, `lite`, `two-gear`.
  Default is unchanged `lite`, so pristine Serein behavior is preserved.
- `BERBERIS_GEAR_THRESHOLD` / `debug.berberis.gear_threshold`: region-entry
  count before gear-up; default `config::kGearSwitchThreshold` = 1000.
- `BERBERIS_GEARUP_MIN_INSNS` / `debug.berberis.gearup_min_insns`: minimum
  guest instructions worth gearing up; default 20. A bailed frontend may
  still install a partial prefix if it captured an in-region back-edge.
- Fallback chain: heavy -> lite -> interpreted. A failed gear-up settles the
  region on lite (no counter) rather than retrying gear-up.

## Compatibility shims applied

Condensed from the `INTEGRATION-NOTES.md` shim inventory (uncommitted delta vs
Serein `62612ea`, 15 tracked files changed plus three untracked paths).

| Area | Shim | Why |
|---|---|---|
| Assembler JSONs | Swapped `insn_def_x86.json` / `insn_def_x86_64.json` to Digitalis superset (AVX/AVX2 forms, `Crc32cx`, operand-use fixes); vendored `gen_asm.py` still works. Reverted the riscv64_to_x86_64 intrinsics JSON swap. | Frontend/backend need encodings absent from Serein; the reverted swap renamed intrinsics and broke the vendored generators. |
| Config flags | Four appended `ConfigFlag` values plus matching `ToString()` names: `disable-heavy-optimizations`, `deterministic-tracing`, `print-irs-as-dot`, `disable-ir-check`. | Additive and default off; read by the heavy tier, no behavior change otherwise. |
| Guest state | `guest_state_arch.h`: trailing aligned `intrinsics_scratch_area`, `kFlagsNZCVMask` (0xC101), ARM FCMP result constants. | Intrinsics scratch and flags used by the frontend; trailing placement keeps every existing member offset (the `offsetof` checks) intact. |
| AVX2 | `PlatformCapabilities::kHasAVX2` from CPUID leaf 7, subleaf 0. | Backend emits AVX2 opcodes gated on this capability; Serein's snapshot did not report it. |
| `EmitInterpretInsn` | Declared in `code_gen_lib.h` and implemented as `Movq rax, pc` then `Jmp32 kEntryInterpret`. | Digitalis emitter path for bailed/simple cases; added alongside `EmitDirectDispatch`. |
| Overlays + genrules | Private `third_party/digitalis_backend/include` listed first on the heavy target only; +269/-2 lines in `src/arm64/CMakeLists.txt` for `bb_heavy_optimizer_arm64` and its generator targets. | Newer Digitalis headers are incompatible with the vendored snapshot; every other target keeps Serein's headers and the riscv64 heavy build is untouched. |
| Vendored `intrinsics.h` | Generated host-side as `berberis/intrinsics/intrinsics.h` by `bb_gen_digitalis_intrinsics` from `gen_tools/gen_text_asm_intrinsics.cc`, placed BEFORE the vendored gen dir (`src/arm64/CMakeLists.txt` lines 413-519). Android/device still picks vendored headers. | The vendored generated header specializes Div/Rem primaries Digitalis renamed. Regeneration procedure: re-run the `bb_digitalis_intrinsics_h` / `bb_gen_digitalis_intrinsics` genrules after any Digitalis input or revision change. |

### Correctness fix during integration

An audit found that the first-gear entry counter's gear-up callback could
corrupt the exit-trampoline frame: a direct `Call` pushed a return address
into a region entry with no valid frame. Fixed by routing the threshold
callback through a Jcc-based tail branch instead of that `Call`, leaving the
trampoline frame intact. Current code in
`src/arm64/lite_translator/lite_translator.cc` (`BeginRegion`) and
`src/arm64/runtime/translator.cc`.

## Build and test results (correctness — already known)

Host build is green at `-O2 -g` with 0 errors; runner at
`/root/build-opt/src/arm64/berberis_program_runner_arm64`. Correctness gates
below were validated by **direct execution** of that runner against the
golden binaries, not by literal `ctest` (see the caveat row). Gate A/B
PASS is a correctness statement only; the FGO performance verdict is recorded
separately below and is FAIL (no improvement).

| Gate | Status | Evidence |
|---|---|---|
| Host build (`-O2 -g`) | PASS | 0 errors; `/root/build-opt/src/arm64/berberis_program_runner_arm64`. |
| Gate A / lite | PASS (direct execution) | 9/9 reproduced tests PASS: `smoke_arm64_hello`, `_glibc_hello`, `_insn_selftest`, `_fp_selftest`, `arm64_m3_loops`, `_flags`, `_fp_minmax`, `_fp_recip`, `_fp_round`. |
| Gate A / two-gear | PASS (direct execution) | Same 9/9 reproduced tests PASS under `two-gear`. |
| Gate A / interpret-only goldens | PASS (direct execution) | 7/7 QEMU controls PASS; goldens byte-identical to lite/interpret-only/two-gear after CRLF normalization. |
| Gate A / reproduced subset | PASS | `=== TOTAL: pass=25 fail=0 ===` (`gate-opt-manual16.log`). |
| Gate B / differential fuzz | PASS | 5/5 classes — `dp_imm`, `dp_reg`, `ldst_gp`, `simd_misc`, `fp_scalar` — seed=1, 20,000 iterations each, 0 mismatches (`gate-opt-fuzz-lf.log`). |
| Literal `ctest` (pre-normalization) | NOT a valid correctness signal | Provisioning + CRLF: golden `.expected` files carry CRLF while generated output is LF, so diff `-`/`+` sides show identical text. `gate-opt2-lite.log`: 27 "Failed", all CRLF-only diffs, plus `arm64_guest_abi` SEGFAULT (`31% tests passed, 27 failed out of 39`). |
| Literal `ctest` (gate-opt3, normalized) | 38/39 PASS | After golden `.expected` CRLF normalization, literal `ctest` gives 38/39 in **both** `lite` and `two-gear`; only `arm64_guest_abi` SEGFAULTs (candidate-only; pristine 26/26). Gate B parity PASS. This is the historical gate-opt3 result; in the current build the `arm64_guest_abi` segfault is **RESOLVED** (40/40 in both gears, `logs/final-ctest-lite.log`, `logs/final-ctest-two-gear.log`). |
| Device build (Android/NDK) | PASS | Final deployed `libberberis_arm64.so` 73,149,104 bytes; sha256 `8ebd0090503192898606a950b6709e033774cc9ffec24e60932c4cb193232865` (rebuilt from the final unified source; the earlier `d4685150…` predates the ABI fix and crashed). ELF64 x86-64 shared object, Android 30, NDK r29 14206865; 18 proxy libs + `libberberis_exec_region.so` also built and deployed as a matched 20-lib set. Logs: `device-build-cand.log`, `device-build-final.log`, `deploy-cand-final.log`. JNI smoke: PASS (FGO launched, resumed its battle, and executed multiple attack animations on the candidate overlay). |

> **CRLF golden-file normalization rerun — COMPLETE (gate-opt3).** Literal `ctest` after normalizing golden `.expected` line endings: **38/39 pass in both `lite` and `two-gear`**; the only failure is `arm64_guest_abi` (SEGFAULT), which is **candidate-only** (pristine passes 26/26). **Gate B parity: PASS.** This was the historical gate-opt3 state; in the current build the `arm64_guest_abi` segfault is **RESOLVED** (40/40 in both gears, `logs/final-ctest-lite.log`, `logs/final-ctest-two-gear.log`).

### Commands to be run

Documented from `<workspace>/scripts\gate-opt-tests.sh` (run inside WSL2;
the script's fork/build paths are `/root/serein-opt` and `/root/build-opt`).
Stages: `build | lite | twogear | interpret | fuzz | all` (default `all`):

```bash
bash <workspace>/scripts/gate-opt-tests.sh [stage]
```

Exact stage commands the script issues:

```bash
ninja -C /root/build-opt
env BERBERIS_TRANSLATION_MODE=lite ctest --test-dir /root/build-opt -j4 --output-on-failure
env BERBERIS_TRANSLATION_MODE=two-gear ctest --test-dir /root/build-opt -j4 --output-on-failure
env BERBERIS_TRANSLATION_MODE=two-gear ctest --test-dir /root/build-opt -R 'smoke_arm64|arm64_m3' --repeat until-pass:1 -j1 --output-on-failure
env BERBERIS_TRANSLATION_MODE=interpret-only ctest --test-dir /root/build-opt -R 'smoke_arm64' --output-on-failure
BERBERIS_TRANSLATION_MODE=two-gear /root/serein-opt/tools/fuzz/run_fuzz.sh -b /root/build-opt -n 20000 -s 1 dp_imm dp_reg ldst_gp simd_misc fp_scalar 2>&1 | tee <workspace>/logs/gate-fuzz-twogear.log | tail -20
```

## Device build and Android CMake wiring

**Device build: GREEN.** The NDK device flavour builds cleanly. Primary
artifact:

| Property | Value |
|---|---|
| Path | `/root/build-cand-android/src/arm64/libberberis_arm64.so` |
| Size | 73,149,104 bytes |
| sha256 | `d46851509b42fd3162a4b9386269a77dff66ac98b9ae88e76b2dc42011387770` |
| Format | ELF64 x86-64 shared object |
| Platform | Android 30 |
| NDK | r29 14206865 |
| BuildID | `2c4cf679a2465f9900a6514a849a25484010350f` |

Also built: 18 proxy libraries plus `libberberis_exec_region.so`. Build log:
`<workspace>/logs/device-build-cand.log`. (On-device JNI smoke remains a
separate, still-pending item.)

**Android CMake wiring (in `src/arm64/CMakeLists.txt`).** The device build is
wired as follows:

- An `if(ANDROID)` block adds the static include dirs: `riscv64_to_all`,
  `riscv64_to_x86_64`, `intrinsics`, `all_to_x86_32_or_x86_64`, and
  `arm64_to_all code_gen_lib`, plus 3 generated-header dirs.
- Four existing INTERFACE header targets are linked.
- Host-only `-l` targets are moved under `if(NOT ANDROID)`.
- `constants_pool.cc` is compiled directly on device.
- `code_gen_lib.cc` is **not** duplicated: the device's `bb_code_gen_lib_arm64`
  provides the old-signature symbols that the vendored shim forwards to.

## Independent review caveats and validation gaps

From independent review (documented here, not resolved by this report):

- **ARM64 `code_gen_lib` variant is correct for the guest:** it uses
  `x[30]/LR`; the alternative `x[RA]=x1` would be wrong. No change needed.
- **Validation gap — host tests do not exercise the ARM64 trampoline ABI:**
  host correctness tests link the riscv64 code-gen archive, so they do not
  validate the ARM64 trampoline ABI. Treat that ABI as unvalidated by the host
  suite.
- **Same-device A/B remains valid:** both arms run on one AVD, so the A/B is
  not confounded by cross-device differences.
- **Documentation — host link-order hazard:** with two archives defining the
  same symbols, host link order is a hazard; recorded as a known caveat.

## Environment decision (lab)

- **Windows-native / WHPX: CLOSED.** The separate `windows-native` AVD booted
  on WHPX (`WHPX(10.0.26300) is installed and usable.`) with the pristine
  Serein overlay and FGO 2.141.1 installed and launched, but every
  renderer/version probe failed at Unity graphics init: FGO showed
  `Error / Unable to initialize the Unity Engine Graphics API.` before
  title screen, download or battle; the guest GL connection reported
  `ANDROID_EMU_gles_max_version_2` in the HostComposition extension string
  (both runs), the host log accumulated 997 `Failed to create EGL fence
  sync: 12288` warnings, and no `-gpu` fallback/CPU/emulator retry was made.
  Verdict: `SCREENING FAIL (blocker, rendering)`; no animation windows and
  no frame times captured (`windows-native/SCREENING-REPORT.md`, 2026-12-13).
  The renderer difference confounds any hypervisor-only comparison.
- **Lab environment: WSL2/KVM + `-gpu host` + `GALLIUM_DRIVER=d3d12`.**
  `/dev/kvm` usable (`KVM (version 12) is installed and usable.`), guest
  flags `fma xsave f16c bmi1 avx2 bmi2`; under this renderer FGO rendered
  correctly (EGL fence-sync warnings non-fatal). All baseline and candidate
  windows use this configuration.

## FGO measurement (Gate 2)

Four valid windows were captured (2 pristine baseline, 2 candidate). Formal
collation: `<workspace>/logs/ab-collation.md`; gate verdict **FAIL**
(candidate p90 49.98 / 49.96 ms > 33.3 ms). See the table and tier-engagement
diagnosis below.

### Tooling staged and preflight (A/B harness)

Tooling staged for the controlled A/B (staging only — no measurement results
claimed here):

- `analyze-window.sh`, `collate-ab.sh`, `deploy-cand.sh` (the latter supports
  `--apply` for the actual deploy and carries a rollback plan).
- Preflight: **GO**. Pristine overlay SHA
  `63e9837ff45f5bdff4510afdf1049197e3a4038c37e8aa30312965b692fd50c9` confirmed.
- Marker format validated on a real prior capture, reproducing p90 = 50.01 ms
  at n = 742/743.
- Preflight state at staging: emulator `emulator-5556`, FGO pid `8208`, Turn 1
  command phase, `127/127` `frameReady`, four output dirs staged.

| run | build | ANIM n | median (ms) | p90 (ms) | p99 (ms) | >50 ms share | WHOLE p90 (ms) |
|---|---|---:|---:|---:|---:|---:|---:|
| baseline1 | pristine Serein | 849 | 33.33 | 49.97 | 113.55 | 9.3% | 49.99 |
| baseline2 | pristine Serein | 769 | 33.33 | 49.98 | 99.97 | 9.0% | 49.74 |
| candidate1 | Digitalis two-gear (default threshold 1000) | 827 | 33.33 | 49.98 | 99.95 | 9.4% | 49.79 |
| candidate2 | Digitalis two-gear (default threshold 1000) | 752 | 33.33 | 49.96 | 116.71 | 8.4% | 49.74 |

All four windows satisfy n >= 500. An earlier candidate2 capture was discarded
and re-run because the attack killed the last enemy and the window caught the
battle-end LOADING transition (n=132, p90 345.89 ms); only the re-run is used.

Method (controlled comparison — hold every non-translator variable fixed):
same FGO build (JP `2.141.1`, versionCode `506`, installed from the same
read-only local splits, no wipe/redownload), same AVD image (`android-30
google_apis x86_64 rev 16`), same renderer (`-gpu host`,
`GALLIUM_DRIVER=d3d12`), same CPU flags (`fma xsave f16c bmi1 avx2 bmi2`),
same tap sequence (`Attack -> card1 -> card2 -> [stamp #1] card3 -> +28 s
[stamp #2]`), same sampler and same analyzer for baseline and candidate.
Use a clone of the `android11` AVD (`android11-cand`), serial `emulator-5556`.
One 70 s `frameReady` window per label via
`bash <workspace>/scripts/cand-scout.sh <label>` (tap #1 stamped at the
third-card tap, tap #2 28 s later; ANIM = #1->#2). Sampler:
`adb shell dumpsys SurfaceFlinger --latency` on the discovered
`SurfaceView - com.aniplex.fategrandorder/...#0` layer, 70 s / 200 ms
cadence. Floor: >=500 valid intervals per window. Analyze with the local
patched copies of `<workspace>/scripts\anim-hostbin.py` and
`anim-tail-diagnose.py` (only the 10^12 -> 10^15 uptime guard differs; dedupe
by the third ns column, ready→ready deltas unchanged); report the
`WHOLE|WINDOW|ANIM|AGG` headlines. Raw output under
`<workspace>/cand-ab\<label>\`. Interleave baseline and candidate windows
only if needed to control for drift; no threshold is relaxed.

### Tier-engagement diagnosis (why the candidate did not improve)

The timed windows above ran with `debug.berberis.translation_mode=two-gear` and
the default gear knobs (`gear_threshold=1000`, `gearup_min_insns=20`) to avoid
the launch crash seen with `gear_threshold=5` (SIGSEGV in
`TrampolineFuncGenerator<unsigned int (void*)>::Func` on the first guest->host
call; avoided with defaults). To confirm the tier actually engages, a separate
verification run used `gear_threshold=200` with file tracing
(`berberis.tracing=heavy.trace`, `berberis.flags=verbose-translation`) and a
70 s scout (`cand-ab/verify/`, p90 50.03 ms with tracing overhead). The trace
(`/data/data/com.aniplex.fategrandorder/heavy.trace`, 12,935 lines) contains:

- **0** `Heavy optimizing 0x... (N bytes)` lines — no region was successfully
  optimized;
- **45** `heavy-bail ... reason=unimplemented` lines, all on the same reason,
  with repeated encodings such as `0x6ee1b800`, `0x4ea1d822`, `0x4ea1d801`,
  `0x4ea1d826` (SIMD/FP arithmetic) and `0xd53b00e5` (MRS/sysreg).

So the gear-up counter did fire, but the SSA frontend bailed on FGO's
instruction mix and execution fell back to lite for every attempted region.
That explains the ~0 ms A/B delta. Both reviewers' concerns were checked and
ruled out as the cause: the deployed `.so` uses the ARM64 code-gen archive and
`x[30]` return-address offset 240 (0 occurrences of `code_gen_lib_riscv64`),
and all 20 libs in the candidate arm came from one matched build (the earlier
translator-only/pristine-proxy mix was replaced and its BuildID confirmed).
Reaching 33.3 ms would require extending the frontend's bail classes for the
common SIMD/FP/sysreg encodings above — a substantially larger change than the
prototype's threshold tuning; no counter-only or scout result is counted as a
pass.

Baseline reference (`<workspace>/RESULTS.md`, Stage B4/B5, 2026-12-13):
whole-window n=2186, median 33.33 ms, p90 49.96 ms, p99 80.84 ms, 8.7% >50
ms; marked anim-only n=1398, median 33.33 ms, p90 49.93 ms, p99 114.86 ms,
8.4% >50 ms — the 49.93 ms anim p90 misses the 33.3 ms bar by ~50%.

Pairwise min/max A/B (`PAIRTEST-AB-REPORT.md`, 2026-12-14) — **Gate 1 PASS,
Gate 2 FAIL (no clear improvement)**: baseline1 anim n=743, median 33.33,
p90 50.01, p99 149.83, >50 ms 10.8%, WHOLE p90 49.97; baseline2 n=834,
median 33.34, p90 49.97, p99 100.05, 8.8%, WHOLE 49.87; template1 n=793,
median 33.33, p90 50.01, p99 116.69, 10.6%, WHOLE 49.96. Baseline repeat
variation 0.04 ms; template−baseline Δp90 = +0.04 ms (none). Gate 2 missed
by ~50% in both builds; no stable-30 claim.

Old profile ceiling (`candidate-profile-plan.md`, from the follow-up
profile): baseline anim p90 49.93 ms vs 33.3 ms needs −16.63 ms (−33.3%);
the only directly reachable bucket (`libndk_translation.so`, 5.85%) has a
ceiling of ≈2.92 ms if deleted entirely — just 17.6% of the required cut.
The diffuse 60.20% JIT bucket has no identified hotspot and the ~30.75%
guest-kernel/pipe + host-blocked GL time is out of reach.

Gate: candidate anim p90 must be <= 33.3 ms across repeated marked animations.
The baseline misses by about 50%; no stable-30 claim unless the gate is met.

### New heavy SIMD/FP support and validation (post-prototype)

This is a separate, later iteration on top of the prototype recorded above. It
does not change the pre-registered stable-30 gate or the earlier A/B verdict:
the old A/B remains **FAIL — no improvement**, and no FPS A/B has been measured
for this iteration. Verdict for this iteration: **host correctness PASS;
device build/deploy PASS; FGO heavy engagement and FPS A/B NO-CLAIM** (startup
blocker below, before any heavy region).

#### Frontend additions

New heavy support in `src/arm64/heavy_optimizer/frontend.cc`:

- Bit-exact FRECPE/FRSQRTE FP32 vector estimates (`.2S`/`.4S`) built from the
  interpreter's exact `RecipEstimate9` / `RecipSqrtEstimate9` fixed-point
  tables, with a normal-range fast path and `PseudoJump(kInterpret)` guards for
  NaN/Inf/zero/denormal edge cases. There is no x86 approximation on this path.
- FP32 pairwise `fmaxp` / `fminp` / `fmaxnmp` / `fminnmp` (`.2S`/`.4S`) through
  the existing `EmitFpPairwiseMinMaxF32Packed` helper.
- `MRS dczid_el0` materializes the guest constant `arm64::kDczidEl0 = 4`.
  Other system registers still bail.
- Fixed a pre-existing SSA bug in `TestNaNMask`: it must test the result of
  `Gen<OrqRegReg>(low, high)`, not the original `low`, or SIMD lanes 2-3 were
  left unguarded. Also fixed a decoder-field mismatch in the new guard: FP
  three-same ops pass `size = sz` (0 = FP32, 1 = FP64), not the two-reg-misc
  `0b10` encoding.

#### Differential test and host validation

New differential test `tests/smoke/fp_selftest_newops_arm64.c` plus its
`.expected` golden, registered as `smoke_arm64_fp_heavy_newops` in
`cmake/smoke_tests.cmake` with a forced gear-up threshold of 1 and minimum 1
instruction, so the heavy tier is engaged during the test.

Host validation results:

- Literal `ctest` **40/40 PASS in both `lite` and `two-gear`**
  (`logs/final-ctest-lite.log`, `logs/final-ctest-two-gear.log`); the new
  forced-heavy ctest passes. This also closes the earlier `arm64_guest_abi`
  segfault noted in the historical gate-opt3 rows above — it no longer
  reproduces in the current build.
- All 17 shapes are bit-exact against the interpreter with heavy engaged.
- Bails in that test dropped from 12 to 4; the 4 remaining are the intentional
  FP64 controls.
- `SHUFPS` appears in the emitted IR, confirming the FP32 pairwise heavy path
  actually runs.
- `logs/final-fuzz.log` is clean.

#### Device library and deployment

New library built by `scripts/build-device-newops.sh`: sha256
`8da1ddbee15d688c2d55f711447442fd888d68cffde9b5642369cafe3241ae6b`, size
73,210,696 bytes. The matched 20-library set was deployed via
`scripts/deploy-newops.sh`, and `/system/lib64/libberberis_arm64.so` was hash
verified on device. The previous known-good library hash was
`8ebd0090503192898606a950b6709e033774cc9ffec24e60932c4cb193232865`.

#### Current device blocker — no FGO measurement for this iteration

> **Superseded by the decisive controlled test below.** The "0 heavy" reading
> recorded here came from tail-only logs and a wrong trace window. The
> controlled test shows the candidate did run heavy regions extensively before
> the crash; this subsection is retained as the earlier, now-corrected diagnosis.

After a fresh AVD reboot, FGO crashes during early Unity native init at
`libunity.so+0x1138178`, SIGSEGV SEGV_MAPERR with fault address
`0xfffffffffffff8` (-8), `x19=0x1600000000000000`, `x20=0x15fffffffffffff8`,
thread `UnityMain`. `newops-logcat.txt:30` logs `Initialized Berberis (aarch64)`
at 02:28:14.980 and the crash at 02:28:16.364, about 1.4 s after init — before
any heavy region was installed. Lite is byte-identical between the old and new
libraries. Fault analysis: `x19`/`x20` are top-byte-ignore tagged pointers;
clearing the tag gives null and -8 (the fault address), so this is a guest Unity
object-pointer dereference.

The pulled traces cannot settle whether heavy ever ran. `logs/heavy-newops.trace`
(2,511 lines; PIDs 3695, 6515) and `logs/heavy-newops2.trace` (3,602 lines; PIDs
3695, 6515, 6728) contain no translation lines of any kind: 0 `translat`, 0
`gear`, 0 `Heavy optimizing`, 0 `heavy-bail`. Those raw counts are facts but are
uninformative here. Both files are append-style accumulations from earlier
sessions ending 02:23:39 / 02:26:50; `Heavy optimizing` lines are gated by
`IsConfigFlagSet(kVerboseTranslation) || IsConfigFlagSet(kPrintTranslatedAddrs)`
(`heavy_optimize_region.cc:71-74`), while `heavy-bail` lines are gated only by
`Tracing::IsOn()` (`frontend.cc:2698`, `2716-2720`). The crashing launches (pid
7073 at 02:28:14.9, pid 7192 at 02:28:45) left zero lines in either trace, and
`scripts/test-launch-configs.sh` had set `berberis.flags` to `none` before the
traces were pulled, so verbose was off. No startup line reports the resolved
translation mode; two-gear being active at launch is strongly indicated by prop
ordering but is not runtime-confirmed.

The same crash signature appears in 4 distinct pids after the newops deployment
and nowhere in the earlier on-disk record (`RESULTS.md`,
`PAIRTEST-AB-REPORT.md`, `cand-ab/`, `pairtest-ab/`, `stage-b-*`), so it cannot
honestly be called a proven pre-existing flake. Equally there is no mechanistic
link to the heavy edits; a Codex second opinion judged the four frontend edits
unlikely to affect startup or non-heavy paths. The crash therefore cannot
decide the regression question.

Therefore no FGO heavy-engagement check and no FPS A/B has been run for this
build. This is explicitly **not a pass and not a regression claim**. A
controlled same-AVD old-vs-new 20-lib test (previous known-good library set,
reboot between arms, identical props and FGO data) is required to decide it
(see Blockers).

#### Deliberate deferral: FCVTZU .2D

The FGO bail word `0x6ee1b800` decodes as `fcvtzu v0.2d,v0.2d` (about 5
occurrences) and remains a heavy bail class. Source evidence:

- In `src/arm64/heavy_optimizer/frontend.cc`, the case
  `Decoder::AdvSimdTwoRegMiscOpcode::kFcvtzuV` around lines 11199-11247
  implements only the FP32 `.2S`/`.4S` form; the guard
  `args.is_fp16 || args.size != 0b10` bails on FP64.
- In `src/arm64/lite_translator/lite_translator_fp.cc`, `VecOp::kFcvtToInt`
  around lines 246-267 returns false for `dbl` (`if (dbl || ...) return
  false`), so lite also defers the FP64 form to the interpreter.

A faithful `.2D` lowering needs a per-lane branchy conversion ladder matching
ARM FCVTZU semantics: NaN and negative values (including -0) map to 0; values
at or above 2^64 map to `UINT64_MAX`; and values in `[2^63, 2^64)` need the
unsigned fix-up. x86 `CVTTPD2DQ` / `CVTSD2SI` only produce signed 64-bit
results and have different out-of-range behavior, so emitting a host-dependent
approximation would violate the bit-exact differential requirement.

Decision: deliberately **DEFER**. FCVTZU `.2D` is documented as a known
remaining bail class and is to be revisited only if a confirmed heavy region
actually reaches it. No heavy-engagement or FPS claim is made on this point.

### Decisive controlled test and current blocker (new heavy iteration)

Verdict for this iteration: **heavy engagement CONFIRMED on the candidate;
crash is candidate-specific (known-good is clean under the identical controlled
setup); bisect DONE — h3 (`MRS dczid_el0`) identified as the crash-causing edit;
root-cause DC-ZVA chain HIGH confidence, exact affected Unity field MEDIUM /
speculative; fixed build (all edits except h3) VERIFIED CLEAN with engagement
PASS; FPS A/B NOT RUN (`AB_ALLOWED=NO`); stable-30 gate unmet and unmeasured —
no stable-30 claim, and no gate relaxed.** Host correctness gates on the fixed
source are COMPLETE (40/40 both gears; see the fixed-source re-verification row
below and FINAL-REPORT.md §4). The later DC ZVA source fix and its differential
test are recorded in FINAL-REPORT.md §10. The earlier A/B verdict above is
unchanged.

#### Controlled-test design and results

`scripts/controlled-launch.sh` holds every non-library variable fixed: same AVD
`emulator-5556`, same FGO install and data, identical props
(`translation_mode=two-gear`, `gear_threshold=200`, `gearup_min_insns=20`,
`tracing=verify-<label>.trace`, `flags=verbose-translation,print-translated-addrs`),
a reboot to a new `boot_id` between deployments, and only the matched 20-lib set
changed.

- Arm 1, known-good (`/root/knowngood-libs`; main sha256
  `8ebd0090503192898606a950b6709e033774cc9ffec24e60932c4cb193232865`): launched
  clean, 6,743 then 9,667 trace lines from the fresh pid only, 12 `heavy-bail`,
  0 `Heavy optimizing`. Repeated as `knowngood2` with the same result: 9,667
  lines, 12 bails.
- Arm 2, candidate (`/root/candidate-libs`; main sha256
  `8da1ddbee15d688c2d55f711447442fd888d68cffde9b5642369cafe3241ae6b`, pulled
  from the device before any deploy): fatal SIGSEGV. Harness flaw in this arm:
  its `pidof` captured a background `JobInfoSchedulerService`, so that pid field
  is misleading; the real FGO main pid 7312 is the one that crashed.

All 19 companion libraries are byte-identical between the two sets; only
`libberberis_arm64.so` differs. The failure therefore tracks the main library
alone, not a proxy or a deployment mismatch.

#### Reliable full-logcat recheck

`scripts/reliable-launch-check.sh` uses full logcat and never a `-t` tail, on the
currently deployed libraries:

- Known-good: `logs/reliable-knowngood-reliable.log` — `fatal_count=0`, single
  FGO process 7387, trace 7,013 lines from 7387 only, `heavy_optimizing=0`,
  `heavy_bail=12`.
- Candidate: `logs/reliable-candidate-reliable.log` — main pid 11277 started at
  03:00:51.575, Berberis init at 03:00:51.628, Fatal signal 11 at 03:00:53.757
  in `UnityMain` (tid 11336) with fault address `0xfffffffffffff8`;
  `fatal_count=1`; background service 11625 appears later. Trace: 743,911 lines,
  `heavy_optimizing=2,661` (2,547 from pid 11277, 114 from 11625),
  `heavy_bail=0`.

#### Heavy-engagement finding (2,547 regions) — earlier "0 heavy" superseded

The candidate heavy code ran extensively before the crash: 2,547 `Heavy
optimizing` lines from the FGO main pid 11277 (2,661 across both pids), with
`heavy_bail=0`. On the known-good arm the same setup produced 12 `heavy-bail`
lines and 0 `Heavy optimizing`, so the new frontend enabled heavy regions that
previously bailed. The earlier "0 heavy regions / 0 heavy-bail" diagnosis is
explicitly **superseded**: it was an artifact of tail-only logging and a wrong
trace window, not evidence that heavy never ran. This finding closes the
engagement question that was previously left open; it does not establish any
frame-time improvement.

#### Guest fault decoding

`llvm-objdump` decodes `libunity.so+0x1138178` as `297f2260 ldp w0,w8,[x19,#-0x8]`.
`x19=x1` is set at `0x1138130`, and `x20=x1-8` at `0x1138138`. The value
`0x1600000000000000` in `x19` is a TBI-tagged null; clearing the tag gives the
`-8` fault address. This is a guest Unity object-pointer dereference at a
negative offset from a null base, reached in early Unity native init.

#### Bisect result: MRS dczid_el0 is the crash-causing edit

Four variants were built from byte-exact known-good source (`/root/serein-knowngood`)
by applying selected `frontend.cc` hunks: h1 includes `hwcap.h`, h2 estimate
tables, h3 `MRS dczid_el0`, h4/h5/h6 FP32 pairwise, h7 FRECPE/FRSQRTE lowering,
h8 `TestNaNMask` SSA fix. Patches are at `logs/bisect-patches/h1.patch` through
`h8.patch`. Results from `launch-variant.sh` / `launch-*.summary` (main hash
prefixes are truncated from the exact sha256 values in those logs):

| Variant | Hunks | Main hash prefix | Verdict | Heavy regions |
|---|---|---|---|---:|
| B | h4,h5,h6,h8 | `4f24df3edd380365` | CLEAN (`fatal_fgo_count=0`) | 37,712 |
| A | h1,h2,h3,h7 | `4ead386b9185df9f` | CRASH (pid 15877) | 2,655 |
| A2 (reciprocals only) | h1,h2,h7 | `6bb27ea2aa17588c` | CLEAN (`fatal_fgo_count=0`) | 37,622 |
| A1 (MRS only) | h1,h3 | `d67c53c898172fb5` | CRASH (pid 28351) | 2,656 |

Ranking and conclusion: A crashes while B is clean, so the cause is in
h1,h2,h3,h7. A2 drops only h3 relative to A and is clean, while A1 keeps only
h1 and h3 and still crashes. h1 alone is inert; h4-h6 are effectively ruled out
by B being clean; h8's changed guards did run but are low plausibility. h3
(`MRS dczid_el0`) is the only hunk that both tracks the crash across all four
variants and is confirmed to execute in early Unity init.

Mechanism (with explicit uncertainty): code review places h3 at the two
known-good MRS bail sites (`linker64+0x6ABC8`, `libc+0x44108`). With h3 applied,
the candidate compiles those MRS-containing memset regions heavy (`MOVL ...0x4`,
`BTQ DZP`, `BS==4` check, 64-byte alignment, 16-byte stores). The guest value
`kDczidEl0=4` is correct — interpreter and lite agree — so the value itself is
not the problem; the change is that a memory-writing memset region moved from
lite to heavy. Trace analysis shows the fatal `ldp [x19,#-8]` is not inside any
heavy-optimized region, and the guest itself passes the TBI-tagged null. The
plausible mechanism is therefore a latent bug in the newly heavy-compiled memset
(or a timing effect), not a bad FRECPE/pairwise result. **The precise internal
mechanism is NOT PROVEN.**

The fixed build was built from scratch into `/root/build-fixed` from byte-exact
known-good source with hunks h1,h2,h4,h5,h6,h7,h8 — every new heavy edit except
h3. Its 20 libraries are in `/root/libs-fixed` and were verified with
`sha256sum -c`. Main library sha256
`5a5fa4a9cb5b90db6a5090f0f3f3241bec86abd1adb49909457da3b21bcfa500`, size
73,152,360 bytes. `logs/fixed-source.diff` is exactly 7 hunks, with
`dczid_el0` absent from the patched `frontend.cc`.

`launch-variant.sh fixed /root/libs-fixed two-gear 200` re-verified that hash
before launch and used props two-gear / 200 / 20 /
`verbose-translation,print-translated-addrs`. Result: **VERDICT=CLEAN**,
`fatal_fgo_count=0`, `HEAVY_REGIONS=37,664` (`logs/launch-fixed.summary`).

Engagement gate: `verify-heavy-engagement.sh fixed-battle` drove FGO to a battle
with the fixed `cand-scout` tap sequence; the process stayed alive with
`fatal_signals=0`. That script's stale-trace heuristic was a **harness bug**:
`berberis.tracing` is system-wide and 774 PIDs shared the trace, so requiring
more than 50% of lines from one PID is invalid. The heuristic was corrected in
the script — conclusive means the trace's first line is the freshly launched
PID, that PID has lines, and at least one `Heavy optimizing` line carries the
fresh PID.

A corrected, non-disruptive analyzer run
(`analyze-engagement-trace.sh fixed-battle-now verify-fixed-battle.trace 617`)
produced `logs/engage-fixed-battle-now.summary`: `trace_lines=8,628,979`,
`trace_first_pid=617`, `launched_pid=617`, `fresh_pid_lines=278,862`,
`heavy_optimizing=37,723`, `heavy_optimizing_fresh_pid=37,723`, `heavy_bail=7`,
`trace_fatal=0`, **ENGAGEMENT=PASS**, `AB_ALLOWED=NO`. The remaining bail
encodings are 5x `insn=0x6ee1b800` (FCVTZU `.2D`, deliberately deferred) and 2x
`insn=0xd53b00e5` (MRS, deliberately reverted). A later pull after the user
drove FGO into a real battle and executed an attack animation
(`logs/engage-fixed-battle-manual.summary`, `logs/engage-fixed-battle-attack.summary`)
showed `heavy_optimizing=57,949` and then `63,620`, all from the same fresh pid
617, still `trace_fatal=0`, the same 7 bail encodings, and **ENGAGEMENT=PASS**
with `AB_ALLOWED=NO`. These are engagement evidence only; no frame-time result
is inferred from them.

#### Root-cause mechanism (confidence labels)

The heavy decoder NOPs DC ZVA, a memory-writing instruction, at
`heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h:2464-2481`;
lite implements it with four 16-byte zero stores at
`lite_translator_atomic.cc:341-362`. With h3 applied, the startup memset regions
(`libc+0x44108`, `linker64+0x6ABC8`) compile heavy, so the bulk-zero loop became
a pointer advance with no stores and left buffers unzeroed. **Core mechanism:
HIGH confidence.** Which exact Unity field became the TBI-tagged null is
**MEDIUM / speculative**; the fatal `ldp [x19,#-8]` itself is not inside any
heavy region and the guest supplies the tagged null. The minimal safe action is
to keep h3 reverted, which the fixed build does. This refines, but does not
weaken, the earlier NOT-PROVEN label on the precise internal chain.

No FPS A/B has been run for this iteration. The A/B plan is preregistered at
`scripts/final-ab-plan.md` but has not been executed. The stable-30 gate
(marked-animation `frameReady` p90 <= 33.3 ms) remains unmet and unmeasured for
the new build; `AB_ALLOWED=NO`, no stable-30 claim, and no threshold or gate is
weakened. Host correctness gates on the fixed source are COMPLETE (40/40 both
gears, forced-heavy newops 1/1, fuzz clean — see the re-verification row below
and FINAL-REPORT.md §4). The subsequent DC ZVA fix is in FINAL-REPORT.md §10.

## Blockers and next steps

- Gate A result: PASS by direct execution (goldens byte-identical after CRLF normalization; 25/25 subset). Literal `ctest` (gate-opt3, normalized): 38/39 in both `lite` and `two-gear`; only `arm64_guest_abi` SEGFAULT (candidate-only; pristine 26/26). The 38/39 figure is the historical gate-opt3 result; in the current build the `arm64_guest_abi` segfault is **RESOLVED** — literal `ctest` is 40/40 in both `lite` and `two-gear` (`logs/final-ctest-lite.log`, `logs/final-ctest-two-gear.log`). The integrity check is closed, not pending.
- Gate B result: PASS by direct execution (two-gear byte-identical to lite/interpret-only; 5/5 fuzz classes, 0 mismatches; no two-gear-only failure). Gate B parity PASS on the normalized literal `ctest` rerun as well.
- Device build result: PASS (Android/NDK device flavour green; artifact details above). JNI smoke result: PASS (FGO launched and ran multiple attack animations on the candidate overlay).
- FGO A/B verdict: **FAIL — no improvement** (candidate anim p90 49.96–49.98 ms
  vs baseline 49.97–49.98 ms; gate is <=33.3 ms). Heavy tier engaged but bailed
  on all 45 attempted regions; see tier-engagement diagnosis above. No
  stable-30 claim.
- Pending (new heavy iteration): the decisive controlled test is **DONE** —
  known-good arms launch clean, the candidate arm crashes fatally with only
  `libberberis_arm64.so` differing, so the crash is candidate-specific, not a
  shared-environment failure. The reliable full-logcat recheck also confirmed
  heavy engagement (2,547 `Heavy optimizing` lines from the FGO main pid),
  superseding the earlier "0 heavy" diagnosis. Bisect is **DONE**: h3
  (`MRS dczid_el0`) is the crash-causing edit (A1/A crash, A2/B clean); the
  DC-ZVA root-cause chain is HIGH confidence and the exact affected Unity field
  is MEDIUM/speculative. The fixed build (all edits except h3) is **VERIFIED
  CLEAN** (`fatal_fgo_count=0`, 37,664 heavy regions) with engagement
  **PASS** in the battle trace (up to 63,620 heavy regions from the launched
   pid, 7 bails, 0 fatals). The A/B is
  still NOT RUN and host correctness gates on the fixed source are COMPLETE: 40/40 literal ctest
   in both gears with the green clang/Ninja config (as-built 38/40; the two
   remaining failures were missing riscv64 binaries, supplied from the
   byte-identical `/root/build-opt` artifacts), forced-heavy newops 1/1 PASS,
   fuzz rc=0 (`logs/fixed2b-*`, `logs/fixed2-*`).
  **`AB_ALLOWED=NO`**: no stable-30 claim, gate unmet and unmeasured, no gate
  relaxation. See the decisive controlled-test section above.

Known residual items (status updated after device CMake wiring):

- Device-flavour intrinsics include dirs — RESOLVED: the static include dirs
  (`riscv64_to_all`, `riscv64_to_x86_64`, `intrinsics`,
  `all_to_x86_32_or_x86_64`, `arm64_to_all code_gen_lib`) and 3 generated-header
  dirs are now added in an `if(ANDROID)` block; four existing INTERFACE header
  targets are linked; host-only `-l` targets moved under `if(NOT ANDROID)`.
- `constants_pool.cc` — RESOLVED: now compiled directly on device.
- `code_gen_lib.cc` — intentionally NOT duplicated on device: the device's
  `bb_code_gen_lib_arm64` provides the old-signature symbols the vendored shim
  forwards to (documented; no action).
- `intrinsics.h` — OPEN maintenance: regenerate with `bb_digitalis_intrinsics_h`
  / `bb_gen_digitalis_intrinsics` whenever the Digitalis revision (`a9749e0`) is
  bumped; generated inputs live under `third_party/digitalis_backend/intrinsics/`.

## DC ZVA correctness fix (later hardening; see FINAL-REPORT.md §10)

Traced the residual DC ZVA hole rather than assuming it closed with the h3
revert. The **heavy** decoder
(`heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h:2464-2481`)
only dispatched `IC IVAU`; `DC ZVA` (`0xd50b742x`, op1=3/CRn=7/CRm=4/op2=1)
hit the catch-all `Nop()`, whose frontend body is empty (`frontend.h:183`), so
a hot region was installed heavy with the zeroing stores silently missing.
Lite (`lite_translator_atomic.cc:341-362`: TBI, `Andq(rdx,-64)`, 4×16-byte zero
stores with recovery points) and the interpreter (`interpreter_impl.h:402-416`:
`addr & ~63` then 64-byte `memset`) establish the semantics: a fixed 64-byte
block, not a runtime register lookup. Because faithful fault semantics are not
expressible in the current MachineIR path, the smallest safe fix routes DC ZVA
to `insn_consumer_->Undefined()` (the existing bail choke point) so the region
falls to lite.

Added `tests/smoke/dczva_selftest_arm64.c` + `.expected` and ctests
`smoke_arm64_dczva_heavy` / `_interp`. Evidence (`logs\dczva-*`): before fix,
forced-heavy left `block_nonzero=64` with 14 heavy regions and 0 bails; after
fix, `block_nonzero=0` with 3 explicit `heavy-bail insn=0xd50b7424` events and
the bail-PC region at 0 bytes, matching the interpreter golden byte-for-byte.
Fresh-host gates: 42/42 literal ctest in both gears, focused 2/2, forced-heavy
newops 1/1, fuzz rc=0. All existing uncommitted changes (including h3 in this
working tree) were preserved; no revert, no device/FGO action, no A/B, no
commit/push. A/B remains NOT RUN and no FPS claim is made.
