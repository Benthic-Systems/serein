# Digitalis heavy tier into Serein: integration notes

> Scrubbed published copy (2026-12-15): absolute local paths genericized; raw evidence logs, AVD data, and game files are not included. Historical statements (e.g. uncommitted/push state at time of writing) describe the original writing date. Code for this research track: commits f6709a5, 88a0361, 401c6cd on branch `digitalis-opt` of Benthic-Systems/serein. See FORK.md.

Working notes for the bounded Digitalis-optimized Serein prototype.
External fork only; nothing here is committed or pushed, and nothing
under `<zero-sail-workspace>` is touched. Serein is GPL-3.0; Digitalis files are
Apache-2.0 (upstream headers preserved on every copied file).

## Exact revisions

| Component | Revision | Source |
|---|---|---|
| Serein base | `62612eaf5d05a36b58cbf935fe97b0098b77d0e2` | github.com/niizam/serein (also pristine at WSL `/root/serein`) |
| Digitalis implementation | `a9749e0ab28e3ca1825e8bfa848e4081888f328c` (branch `android16`) | github.com/DigitalisX64/platform_frameworks_libs_binary_translation |
| Digitalis entry/docs | `c7635d134925f0bd615b03385121e1d8af366094` (branch `android16`) | github.com/DigitalisX64/digitalis |

Local clones: this fork (Serein) at `<this-fork-clone>`
(branch `digitalis-opt`, uncommitted), Digitalis upstream at
`<workspace>/digitalis-upstream`.

## Integration direction (decided)

Keep Serein as the base: its Android 11 deployment (CMake/NDK device
flavour, overlay installer, proxy libraries) is the hard-won part.
Port Digitalis's ARM64 heavy-optimizer tier in, with Serein's existing
lite tier preserved as the selectable fallback.

Why this is tractable:

- Serein already vendors the shared x86_64 backend under
  `third_party/berberis/backend/` (used by its riscv64-to-x86_64 heavy
  build), and its translation cache already has the two-gear state
  machine pieces: `invocation_counter`, `Kind::kHeavyOptimized`,
  `LockForGearUpTranslation`, `config::kGearSwitchThreshold = 1000`.
- What is missing is the ARM64 heavy frontend
  (`heavy_optimizer/arm64/frontend.{h,cc}`, ~835 KB single TU) and the
  runtime wiring (counter-threshold callback is currently a fatal stub
  in Serein's ARM64 driver).

## Staged slice (87 files, unwired)

Under `third_party/digitalis-staging/` mirroring upstream layout:
heavy_optimizer/arm64 sources + headers, the AOSP-style ARM64 decoder
(`decoder.h` 317 KB + `semantics_player.h`), backend x86_64/common
sources and headers, and Digitalis's `runtime/arm64/translator*` as the
wiring reference.

## Known interface gaps to close during the port

1. Serein's ARM64 decoder is its own (`src/arm64/decoder/...`, no
   `semantics_player.h`); Digitalis's frontend implements the AOSP
   `SemanticsListener` interface. Plan: give the heavy tier its own
   decoder include dir (per-target in CMake) so lite keeps Serein's
   decoder untouched. Newest Digitalis commit also adds an optional
   `listener_->MoveRegister(...)` hook used via concepts; backport or
   pin accordingly.
2. Serein's ARM64 driver `src/arm64/runtime/translator.cc` lacks
   `InstallTranslated(...)` and a real
   `berberis_HandleLiteCounterThresholdReached`; Digitalis's
   `translator_x86_64.cc` has both. Port that wiring, keeping a
   mode/property switch (host env + `debug.berberis.*` device props,
   mirroring `BERBERIS_LITE_OPTS`) so the lite path stays selectable.
3. Digitalis backend headers are newer than Serein's vendored snapshot
   (`machine_ir.h`: 42,561 vs 13,085 bytes). Compile will show which
   APIs the frontend truly needs; prefer the smallest backend slice
   that satisfies the frontend over a wholesale backend replacement,
   and do not break the riscv64 heavy build that uses the vendored
   backend.
4. Frontend computes guest offsets with
   `offsetof(ThreadState, cpu.x[0])` / `cpu.sp` / `cpu.flags`, so
   layout compatibility is checked at compile time against Serein's
   `ThreadState`; mismatches surface as compile errors, not silent
   corruption.

## Verification gates (host first, then device)

- Gate A: existing ctest suite unchanged (510-form insn selftest,
  245-form FP selftest, M3 suite incl. `loops`/`flags`, unit tests),
  run under interpret-only, lite, and the new tier on identical guest
  binaries; tier toggle via env/property.
- Gate B: differential fuzz (22 classes) tier vs interpreter vs qemu.
- Device: JNI smoke test (`JNITEST DONE 8/8`) on a cloned AVD only.
- FGO: baseline-vs-candidate frameReady comparison on the clone
  (marked animation windows, >=500 valid intervals each, animation
  median/p90/p99/>50 ms share). 33.3 ms gate; no stable-30 claim
  unless the production-frame gate is actually met.

## Compatibility shims applied (fork diffs vs Serein 62612ea)

All of the below is the uncommitted working-tree delta against Serein
`62612eaf5d05a36b58cbf935fe97b0098b77d0e2`. Inventory grounded in
`git status --short` and `git diff --stat` at the time of writing: 15
tracked files changed (720 insertions, 107 deletions), plus three
untracked paths: `INTEGRATION-NOTES.md`, `src/arm64/heavy_optimizer/`,
`third_party/digitalis_backend/`. Paths are relative to
`<this-fork-clone>`. Every item was checked against
the actual diff hunks or the on-disk files, not assumed.

### 1. Vendored assembler instruction JSONs replaced with Digitalis versions

- `third_party/berberis/assembler/instructions/insn_def_x86.json` (274-line
  change block) and `.../insn_def_x86_64.json` (38-line change block).
- Rationale: the Digitalis frontend/backend need a superset of the
  vendored encodings. The diff adds AVX/AVX2 forms absent from Serein
  (`Vpsllvd`, `Vpsllvq`, `Vpsravd`, `Vpsrlvd`, `Vpsrlvq`, `Vpblendw`,
  `Vphaddd`, `Vphaddw`, `Vpmaddwd`, `Vpmuldq`, `Vpsignb`), `Crc32cx`
  (SSE4.2) on x86_64, re-groups `Btq`/`CmpqImm8` and `Bt`/`CmpwImm8`/
  `CmplImm8` with their shared opcode entries, and corrects operand
  usages (`use_def` -> `def`, e.g. `Vmovlps`, `Shrxl`, `Shrxq`,
  `Vrsqrtps`). Serein's vendored `gen_asm.py` was verified compatible
  with the superset, so its normal assembler genrule still works
  unchanged.
- Reverted experiment: vendoring the Digitalis `riscv64_to_x86_64`
  intrinsics JSONs over
  `third_party/berberis/intrinsics/riscv64_to_x86_64/machine_ir_intrinsic_binding.json`
  and `.../macro_def.json` was tried and then reverted; both files are
  pristine (absent from `git status`). Rationale: their intrinsics
  renames break the vendored `gen_lir.py`/`gen_intrinsics.py`
  generators, which still expect Serein's names. The private genrules
  in item 7 instead feed Digitalis's copies from
  `third_party/digitalis_backend/intrinsics/` to Digitalis's own
  generators, leaving the vendored riscv64 heavy build untouched.

### 2. Additive config flags in third_party/berberis/base

- `third_party/berberis/base/include/berberis/base/config_globals.h`
  (+6 lines): four new `ConfigFlag` enum values after
  `kPlatformCustomCPUCapability` and before `kNumConfigFlags`:
  `kDisableHeavyOptimizations`, `kDeterministicTracing`,
  `kPrintIRsAsDot`, `kDisableIrCheck`.
- `third_party/berberis/base/config_globals_custom.cc` (+8 lines):
  matching `ToString()` names `disable-heavy-optimizations`,
  `deterministic-tracing`, `print-irs-as-dot`, `disable-ir-check`.
- Rationale: the Digitalis heavy tier reads these flags. Appending them
  keeps the enum additive and default off (only set via `BERBERIS_FLAGS`
  / `ro.berberis.flags`), so existing behavior is unchanged.

### 3. Vendored ARM64 guest state (guest_state_arch.h)

- `third_party/berberis/guest_state/arm64/include/berberis/guest_state/guest_state_arch.h`
  (+16 lines).
- Adds `#include "berberis/base/config.h"`.
- Appends a trailing `ThreadState` member:
  `alignas(config::kScratchAreaAlign) uint8_t`
  `intrinsics_scratch_area[config::kScratchAreaSize];`. Rationale:
  Digitalis-emitted intrinsics need a scratch area; trailing placement
  keeps every existing member offset (and the frontend's `offsetof`
  checks on `cpu.x`/`cpu.sp`/`cpu.flags`) unchanged.
- Adds, after `kGuestCacheLineSize`: `kFlagsNZCVMask` (the NZCV bits of
  `cpu.flags`, `0xC101` on x86_64) and `kFlagsFpGreater`,
  `kFlagsFpLess`, `kFlagsFpEqual`, `kFlagsFpUnordered` (ARM FCMP result
  encodings), used by the heavy frontend.

### 4. AVX2 capability

- `third_party/berberis/runtime_primitives/include/berberis/runtime_primitives/platform.h`
  (+2 lines): `bool kHasAVX2` in `PlatformCapabilities` plus an inline
  const ref `kHasAVX2`.
- `third_party/berberis/runtime_primitives/platform.cc` (+1 line):
  `kHasAVX2 = ebx & bit_AVX2` from CPUID leaf 7, subleaf 0.
- Rationale: the Digitalis backend emits AVX2 opcodes and gates them on
  this capability; Serein's snapshot did not report it.

### 5. EmitInterpretInsn in code_gen_lib

- `third_party/berberis/code_gen_lib/include/berberis/code_gen_lib/code_gen_lib.h`
  (+1 line): declaration in the `__x86_64__` section.
- `third_party/berberis/code_gen_lib/all_to_x86_64/code_gen_lib.cc`
  (+5 lines): implementation, `Movq rax, pc` then `Jmp32 kEntryInterpret`.
- Rationale: a Digitalis addition used by its backend emitter for
  bailed/simple cases; added additively alongside `EmitDirectDispatch`.

### 6. Overlay private headers (third_party/digitalis_backend/include/)

Digitalis backend headers are newer than Serein's vendored snapshot and
incompatible in places (the vendored `machine_ir.h` is 13,085 vs
42,561 bytes), so the heavy target gets its own include dir listed
first and PRIVATE, while every other target keeps Serein's headers.
The overlay tree (verified by listing the directory) contains:
- `berberis/backend/**`: `code_emitter.h`; `common/` (lifetime,
  lifetime_analysis, machine_ir, machine_ir_builder, machine_ir_opt,
  reg_alloc); `x86_64/` (code_emit, code_gen, context_liveness_analyzer,
  insn_folding, liveness_analyzer, local/loop guest context optimizers,
  machine_ir, machine_ir_analysis/builder/check/opt/test_corpus,
  memory_operand, place_blocks_before_branch_targets,
  read_flags_optimizer, remove_nop_reg_moves, rename_copy_uses,
  rename_vregs, use_lea_for_copied_adds, use_vex_three_operand_forms,
  vreg_bit_set).
- `berberis/device_arch_info/**`: `common/`, `riscv64/`, `x86_32/`,
  `x86_32_or_x86_64/`, `x86_64/device_arch_info.h`.
- `berberis/assembler/{x86_64.h,x86_32_or_x86_64.h}`: Digitalis's
  renamed assembler headers (their generated inl headers are private
  too, see item 7).
- `berberis/intrinsics/` macro-assembler chain: `macro_assembler.h`,
  `macro_assembler_{arith,bitmanip,floating_point}_impl.h`,
  `all_to_x86_32_or_x86_64/macro_assembler{,-impl,-inl}.h`,
  `all_to_x86_64/macro_assembler{,-impl}.h`, the
  `text_assembler_x86_32_or_x86_64.h` and
  `verifier_assembler_x86_32_or_x86_64.h` helpers, the
  `constants_pool.h` variants (root, `common/`,
  `all_to_x86_32_or_x86_64/`, `all_to_x86_64/`), plus
  `common/intrinsics_float.h`, `common/intrinsics_bindings.h` and
  `common/intrinsics.h`.
- `berberis/base/{string_literal.h,algorithm.h}`: Digitalis-only or
  augmented helpers that the backend headers include.

Intentionally trimmed away (absent from the overlay, so they resolve to
Serein's vendored copies): `guest_rounding_modes.h`, `intrinsics_args.h`,
`intrinsics_atomics_impl.h`, `intrinsics_bitmanip_impl.h`,
`intrinsics_fixed_point_impl.h`, `intrinsics_floating_point_impl.h`,
`intrinsics_process_bindings.h`, `simd_register.h`, `type_traits.h`,
`vector_intrinsics.h`, `verifier_assembler.h`, root
`intrinsics_float.h`, and `all_to_*/intrinsics_float.h`. Rationale:
overlay copies caused Div/Rem primary mismatches against the vendored
intrinsics machinery; the `constants_pool.h` variants were trimmed too
but later restored (see the four present variants above).

### 7. Genrules added in src/arm64/CMakeLists.txt

+269/-2 lines: a new `bb_heavy_optimizer_arm64` target, also linked into
`bb_runtime_arm64`. Generation is PRIVATE to that target and uses
Digitalis's `gen_tools` scripts plus `intrinsics/` JSON inputs:
- MachineIR headers/sources: `gen_lir.py --headers/--sources` from
  `lir_instructions.json`, `machine_ir_intrinsic_binding.json`,
  `arm64_to_x86_64/machine_ir_intrinsic_binding.json`, the two
  `insn_def_x86{,_64}.json` and the three `macro_def.json` files,
  producing `insn-inl_x86_64.h`, `machine_info_x86_64-inl.h`,
  `machine_opcode_x86_64-inl.h`, `gen_machine_ir_x86_64-inl.h`,
  `gen_code_emit_x86_64.cc`, `gen_code_debug_x86_64.cc`.
- Assembler `gen_assembler_x86_32_or_x86_64-inl.h` and
  `gen_assembler_x86_64-inl.h` via `gen_asm.py`.
- `device_insn_info-inl.h` (four arch variants) via
  `gen_device_insn_info.py`, and `machine_reg_class-inl.h` via
  `gen_reg_class.py` from `device_arch_info/x86_64/reg_class_def.json`.
- `macro_assembler_interface-inl.h` x3 (all_to_x86_32_or_x86_64,
  all_to_x86_64, riscv64_to_x86_64) via `gen_asm.py`.
- Intrinsics public headers x6 (`intrinsics-inl.h`,
  `intrinsics_process_bindings-inl.h` and four
  `*_intrinsics_hooks-inl.h`) via `gen_intrinsics.py`, from
  `riscv64_to_all/intrinsic_def.json`.
- IN PROGRESS: no `textasm/tool/intrinsics.h` genrule is in the file
  yet. `gen_tools/gen_text_asm_intrinsics.cc` is vendored, but CMake
  does not generate that header; tracked as a known gap, not a shim
  already applied.

### 8. New source trees

- `src/arm64/heavy_optimizer/`: `frontend.{h,cc}`,
  `heavy_optimize_region.cc`, the public
  `include/berberis/heavy_optimizer/arm64/heavy_optimize_region.h`, the
  AOSP decoder pair under `decoder_include/berberis/decoder/arm64/`
  (`decoder.h`, `semantics_player.h`), and intrinsic headers
  (`call_intrinsic.h`, `inline_intrinsic.h`, `simd_register.h` plus
  their `riscv64/` copies). The top-level `call_intrinsic.h` and
  `inline_intrinsic.h` include `"riscv64/..."` (upstream's
  `"../riscv64/..."` adjusted for this layout); `simd_register.h`
  still includes `"../riscv64/simd_register.h"`.
- `third_party/digitalis_backend/`: backend sources (`x86_64/*.cc`,
  `common/*.cc`), `gen_lir.py`/`gen_lir_lib.py`, the `gen_tools/`
  scripts (`gen_asm.py`, `asm_defs.py`, `gen_device_insn_info{,_lib}.py`,
  `gen_reg_class{,_lib}.py`, `gen_intrinsics.py`,
  `gen_text_asm_intrinsics.cc`), intrinsics JSON inputs
  (`machine_ir_intrinsic_binding.json`, `macro_def.json` x3,
  `arm64_to_x86_64/machine_ir_intrinsic_binding.json`,
  `riscv64_to_all/intrinsic_def.json`), `x86_64/lir_instructions.json`
  and `device_arch_info/x86_64/reg_class_def.json`. Copied files retain
  upstream Apache-2.0 headers.

### 9. Serein-side runtime and lite wiring

- `src/arm64/runtime/translator.cc` (+152 lines): three-way mode
  selection from `BERBERIS_TRANSLATION_MODE` /
  `debug.berberis.translation_mode` (`interpret-only`, `lite` default,
  `two-gear`); `TranslateRegion(pc, gear_up)` is gear-aware and uses
  `LockForGearUpTranslation` for the second gear, installing
  `GuestCodeEntry::Kind::kHeavyOptimized` via `HeavyOptimizeRegion`
  when the frontend succeeds and meets `GetGearUpMinInsns` (default 20)
  or captured an in-region back-edge. First-gear lite regions get a
  `LiteTranslateParams` counter; the formerly fatal
  `berberis_HandleLiteCounterThresholdReached` now calls
  `TranslateRegion(..., /*gear_up=*/true)`. `BERBERIS_GEAR_THRESHOLD`
  and `BERBERIS_GEARUP_MIN_INSNS` (with device props) are measurement
  knobs.
- `src/arm64/lite_translator/include/berberis/lite_translator/arm64/lite_translator.h`
  (+11 lines): `SetEntryCounter()` plus `entry_counter_` and
  `entry_counter_threshold_` members.
- `src/arm64/lite_translator/include/berberis/lite_translator/arm64/lite_translate_region.h`
  (+17 lines): `LiteTranslateParams` (`counter_location`,
  `counter_threshold` defaulting to `config::kGearSwitchThreshold`)
  and a trailing `params` argument on `TryLiteTranslateRegion`.
- `lite_translate_region.cc` (+6 lines) and `lite_translator.cc`
  (+21 lines): forward `params` into `SetEntryCounter`; `BeginRegion`
  emits the entry counter (reset, increment, compare, conditional call
  to `berberis_HandleLiteCounterThresholdReached`) before the loop head
  so it counts region entries, using `rcx` as scratch at region entry.
