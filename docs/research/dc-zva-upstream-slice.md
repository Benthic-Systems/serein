# DC ZVA upstream slice: regression test only

Date: 2026-12-15. Status: slice verified on the fork; upstream PR open
([niizam/serein#1](https://github.com/niizam/serein/pull/1)). This is a
correctness/test page only; it makes no performance claim.

## What the DC ZVA issue was

During Part 1.5, the heavy optimizer port added a private heavy-tier
decoder (`src/arm64/heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h`).
Its SYS/cache handling dispatched only `IC IVAU` to a frontend handler;
every other cache operation, including `DC ZVA` (encoding `0xd50b742x`),
fell through to `insn_consumer_->Nop()`. The heavy frontend's `Nop()` is an
empty body, so the zeroing stores were simply dropped and the region was
still installed as optimized code.

With the `MRS dczid_el0` experiment enabled, startup `memset` regions
(libc / linker64) compiled into the heavy tier, their `DC ZVA` became a
pointer advance with no stores, and buffers stayed unzeroed. The guest
then dereferenced a tagged null and crashed during startup. The fix in
the fork is to route `DC ZVA` in the heavy decoder to the existing
`Undefined()` bail path, so the region falls back to lite, where the
instruction is translated correctly. Details are in
[FINAL-REPORT.md](FINAL-REPORT.md) section 10.

## Why upstream lite was already correct

The bug was confined to the ported heavy decoder; it was never in this
repository's lite translator or interpreter:

- **Lite** (`lite_translator_atomic.cc`): applies TBI, rounds the guest
  address down with `Andq(rdx, -64)`, and emits four 16-byte zero stores
  with recovery points.
- **Interpreter** (`interpreter_impl.h`): computes `addr = reg & ~63`,
  probes the access, then does `memset(addr, 0, 64)`.
- Both treat the block size as a compile-time guest constant of 64 bytes
  (`kDcZvaBlockSize = 64`, consistent with `DCZID_EL0.BS = 4`).

So upstream has no DC ZVA correctness defect to fix here; what it lacks is
regression coverage for those existing paths.

## Why only the regression test slice is proposed upstream

The heavy decoder, the Digitalis backend, and the two-gear heavy-vs-lite
differential are Benthic Systems fork work (`digitalis-opt`) and are not
part of upstream. Bundling them into an upstream PR would mean shipping a
large fork-only optimizer and decoder change to fix a bug that upstream
does not have.

Instead, a small test-only slice was created directly on upstream
`62612ea` as branch `dc-zva-smoke` (commit `fb35642`, single commit, no
behavior change). It reuses the shared freestanding guest and
interpreter-semantics golden from the fork's DC ZVA differential, adding
coverage for the lite/interpreter path that upstream already ships. The
heavy-tier two-gear differential stays in the fork.

## Files touched (slice)

Base: upstream `main` at `62612ea`.

| File | Change |
|---|---|
| `tests/smoke/dczva_selftest_arm64.c` | New freestanding guest (no libc; raw write/exit_group syscalls). |
| `tests/smoke/dczva_selftest_arm64.expected` | New golden: `block_nonzero=0`, `outside_nonzero=192`, `hash=5d3ae457e8f2f335`. |
| `cmake/smoke_tests.cmake` | Registers test `smoke_arm64_dczva` using `bb_program_runner_arm64` and the guest target `dczva_selftest_arm64`. |

The guest target name in CMake is `guest_dczva_selftest_arm64` (generated
by `bb_guest_program_src`); build it by that name.

## Test semantics

- A 64-byte-aligned 256-byte buffer is filled with a nonzero pattern
  (`0x5A + (i & 0x3f)`) on each of 256 iterations.
- `dc zva` is issued on `&buf[96]`, which lies 32 bytes into the 64-byte
  block starting at `buf+64`. The instruction must align the address down
  to 64 bytes and zero **exactly** that 64-byte block: `buf[64..128)`.
- Output reports nonzero bytes inside the block
  (`block_nonzero=0`), nonzero bytes outside it (`outside_nonzero=192`,
  i.e. the other three 64-byte blocks untouched), and an FNV-1a 64 hash of
  the whole buffer. All three are compared byte-for-byte to the golden.
- If `DC ZVA` is skipped, `block_nonzero=64` and the hash diverges.
- `qemu-user` is deliberately **not** the oracle: its DC ZVA block model
  diverged from Linux (it zeroed the whole test buffer when the golden was
  produced). The golden encodes the interpreter/lite semantics.

## Verification (on the fork, x86_64 Linux WSL2, clang 21.1.8 + Ninja)

Slice `dc-zva-smoke` @ `fb35642`, fresh build directory:

- configure: 0; build: 0 for `bb_program_runner_arm64` +
  `guest_dczva_selftest_arm64`; `ctest -R smoke_arm64_dczva`:
  1/1 passed (`smoke_arm64_dczva`, 0.04 s), 0 failed.

Final fork tip `digitalis-opt` @ `594df4e`, fresh full build directory:

- configure: 0; full build: 0; full `ctest`: **42/42 passed, 0 failed**
  in 6.14 s (43 tests registered, 1 disabled: `berberis_host_tests`).

Neither run is a performance measurement.

## Honest caveats

- The interim fork commits C1–C3 (`f6709a5`, `88a0361`, `401c6cd`) each
  contain a stray handwritten
  `third_party/berberis/intrinsics/riscv64_to_x86_64/include/berberis/intrinsics/intrinsics.h`
  that shadowed the generated header, so those intermediate commits do
  not build standalone. The fix-forward commit `594df4e` removes the
  stray header; `594df4e` is the verified tip. History was not rewritten
  or force-pushed.
- The slice was smoke-built and tested on the Benthic Systems fork only;
  it has not yet run in upstream CI. No performance claim (the Part 1.5
  frozen A/B failed its stable-30 gate; see
  [ab-collation-final.md](ab-collation-final.md)).
- The fork's heavy-tier DC ZVA fix and two-gear differential
  (`smoke_arm64_dczva_heavy` / `smoke_arm64_dczva_interp`) remain fork-only.
