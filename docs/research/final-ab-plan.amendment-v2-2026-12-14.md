# Amendment v2 to the preregistered final A/B plan (2026-12-14)

> Scrubbed published copy (2026-12-15): absolute local paths genericized; raw evidence logs, AVD data, and game files are not included. Historical statements (e.g. uncommitted/push state at time of writing) describe the original writing date. Code for this research track: commits f6709a5, 88a0361, 401c6cd on branch `digitalis-opt` of Benthic-Systems/serein. See FORK.md.

User-authorized replacement of the v1 whole-region DC ZVA bail with a
native DC ZVA lowering, after v1 produced zero heavy regions. Only
candidate identity/source clauses changed; §2-§4 measurement method is
unchanged from the original preregistration.

# Final A/B plan — Digitalis heavy tier in Serein / FGO (PREREGISTERED)

**Status: PREREGISTERED — AMENDED v2 (2026-12-14) — NOT EXECUTED.** User authorization
granted 2026-12-14 for a corrected heavy DC ZVA lowering after v1's whole-region
bail drove heavy engagement to zero. Do not run any of this until the fixed build
(all edits except h3 / MRS `dczid_el0`, **plus** a native DC ZVA lowering: TBI,
align-down to 64 bytes, four 16-byte zero stores with recovery points) has been
verified per Section 1. The only changes from the original preregistration are
the candidate set path/source properties and the narrowly scoped build
authorization in §5; the measurement method (§2-§4) is unchanged. Artifacts:
`<workspace>/logs\final-ab\final-ab-plan.amendment-v1-2026-12-14.md` and
`final-ab-plan.amendment-v2-2026-12-14.md`.
This document freezes the arms, order, sampler, analyzer, tap sequence and gate
*before* any measurement so the result cannot be re-scoped after seeing numbers.

- Workspace: `<workspace>` (WSL2 path `<workspace>`). Run all commands
  **inside WSL2 Ubuntu-26.04 as root**. This document itself only writes this file.
- AVD serial: `emulator-5556` (the serial used by `cand-scout.sh:14`,
  `controlled-launch.sh:18`, `verify-heavy-engagement.sh:38`). Do **not** use the
  old `emulator-5554` pairtest scout.
- Renderer / emulator launch (unchanged from `stage-a3-boot.sh:110`):
  `GALLIUM_DRIVER=d3d12 emulator -avd android11 -gpu host -no-snapshot-save -qemu -cpu android64,+fma,+avx2,+bmi1,+bmi2`
  Do not switch to swiftshader, VirGL, WHPX/Windows, or any other renderer/CPU
  configuration between arms.

---

## 1. Preconditions checklist (AB_ALLOWED gate) — all must be ticked before timing

- [ ] **Fixed build verified.** The matched 20-lib set from `/root/libs-dczva-correct`
      (all edits applied **except** h3 `MRS dczid_el0`, **plus** a native heavy DC ZVA
      lowering: `DcZva(rt)` callback, TBI, align-down to 64 bytes, four 16-byte zero
      stores with recovery points) is deployed and launches FGO cleanly, with
      **no** `Fatal signal` attributed to `com.aniplex.fategrandorder`. Source
      properties must be proven first from the immutable snapshot
      `/root/dczva-correct-src`: DC ZVA natively lowered (no `Undefined()` bail),
      h3 absent. Verification is via
      `bash <workspace>/scripts/launch-variant.sh final-verify /root/libs-dczva-correct two-gear 200 reboot`
      (full-logcat + process-enumeration verdict, `launch-variant.sh:15-47,152-217`);
      require `VERDICT=CLEAN`. No result is claimed if this is pending.
- [ ] **Fixed lib hash recorded on device.** After deployment, record with
      `/root/Android/Sdk/platform-tools/adb -s emulator-5556 shell sha256sum /system/lib64/libberberis_arm64.so`
      into `<workspace>/logs\final-ab\final-verify.hash.txt`. This hash is the
      **candidate hash** — fill it into Section 2 and the final report once known.
      It must differ from the baseline hash below. (Hash-recording pattern:
      `controlled-launch.sh:74`, `inspect-libsets.sh:12-13`.)
- [ ] **Two-gear mode verified by trace PID match.** Set props in the exact order
      of `controlled-launch.sh:61-65` / `verify-heavy-engagement.sh:71-75`
      (`debug.berberis.translation_mode=two-gear`,
      `debug.berberis.gear_threshold=200`, `debug.berberis.gearup_min_insns=20`,
      `berberis.tracing=<trace>`, `berberis.flags=verbose-translation,print-translated-addrs`).
      Confirm `TRACE_PID_MATCH=YES` in `logs\controlled-final-*.log`
      (`controlled-launch.sh:93-97`) and `trace_pid_check=yes` /
      `trace_first_pid=<fresh pid>` / `verbose_check=yes` in the engagement
      summary. There is no startup line that prints the resolved mode, so the
      getprops readback + trace-PID match is the authoritative check.
- [ ] **Heavy engagement confirmed in a battle trace.** Run
      `bash <workspace>/scripts/verify-heavy-engagement.sh fixed-final`
      and require, in `<workspace>/logs\engage-fixed-final.summary`:
      `ENGAGEMENT=PASS`, `heavy_optimizing >= 1`, `trace_pid_check=yes`,
      `verbose_check=yes`, `crashed=no`. This is the **AB_ALLOWED gate**: it is
      the authorization to proceed only when combined with the rest of this
      checklist. Note `verify-heavy-engagement.sh:239` prints `AB_ALLOWED=NO`
      unconditionally — that is by design ("engagement gate only, never an A/B
      authorization") and is **not** a denial of this preregistered A/B; this
      document is the authorization, effective only after every box above is ticked.
      (Prior clean-variant evidence, not a substitute for this gate: Variant B
      37,712 heavy regions, A2 37,622, MRS edit reverted —
      `PROTOTYPE-REPORT.md:539-566`.)
- [ ] **Reboot between arms** (see Section 3, step 1 of each arm): each arm starts
      from a fresh `boot_id` so one-shot translation-mode/flag statics are cleared
      (`controlled-launch.sh:34-46`).
- [ ] **Identical props / data / tap sequence / sampler / analyzer** across all
      four windows, exactly as frozen in Sections 2-3. Same FGO build and data
      (no wipe, no redownload). No tracer running during timed captures:
      `berberis.tracing` and `berberis.flags` cleared for timing only
      (`run-candidate-windows.sh:134-135`).
- [ ] **FGO at a battle command phase with the Attack button visible**
      (`run-candidate-windows.sh:136-138`) before each timed window.

---

## 2. Arms, order, repetition, windows

| Arm | Matched 20-lib set (build dir) | Main `libberberis_arm64.so` sha256 | Timed window labels |
|---|---|---|---|
| Baseline (known-good) | `/root/knowngood-libs` | `8ebd0090503192898606a950b6709e033774cc9ffec24e60932c4cb193232865` (full; manifest `logs\knowngood-manifest.txt`) | `baseline1`, `baseline2` |
| Candidate (all edits except h3/MRS, **plus native DC ZVA lowering**) | `/root/libs-dczva-correct` (built from `/root/dczva-correct-src`) | **TBD — fill from Section 1 device hash** | `candidate1`, `candidate2` |

- **Order (interleaved, preregistered): A / B / A / B** in time =
  `baseline1` → `candidate1` → `baseline2` → `candidate2`. A full arm
  reset/reboot+deploy+prop setup happens **before each of the four windows**
  (see Section 3); this is stricter than the old block-style
  `run-baseline-windows.sh` / `run-candidate-windows.sh` (which run two windows
  per arm without reboot). The labels are chosen to match `collate-ab.sh:26-28`
  so the existing collator can be reused unchanged.
- **Windows per arm:** 2 marked-animation windows (4 total). Each window is one
  `cand-scout.sh` invocation = one 70 s `frameReady` capture with a marked
  attack animation (`tap #1` → `tap #2` = ANIM bracket).
- **Target interval count:** >= 500 valid `frameReady` intervals **per window**
  (ANIM n >= 500 and WHOLE dedup n >= 500), hence >= 1000 pooled per arm. Prior
  windows yielded ~750-850 ANIM intervals, so this is a realistic target, not a
  relaxed bar.
- **Archive prior raw data before starting** (so the old prototype verdict is
  never reused and no data is overwritten silently):
  ```
  mkdir -p <workspace>/logs/final-ab
  for L in baseline1 baseline2 candidate1 candidate2; do
    [ -d "<workspace>/cand-ab/$L" ] && \
      mv "<workspace>/cand-ab/$L" "<workspace>/logs/final-ab/prior-$L"
  done
  ```
  The old `logs\ab-collation.md` (2026-12-14, baseline p90 49.97 / candidate
  49.96-49.98, heavy bailed 45/45) is archived as historical only and is **not**
  carried into this iteration's verdict.

---

## 3. Exact step-by-step commands (reuse existing scripts only)

All paths below are WSL2; `<workspace>/...` is the Windows view. Raw per-window
captures land in the canonical `<workspace>/cand-ab\<label>\` because
`cand-scout.sh:16` and `collate-ab.sh:168` read/write there. Plan-level control
artifacts (hashes, props, gate outputs, collation) go in the new subdir
`<workspace>/logs\final-ab\`.

**Frozen controls (do not vary):**
- Tap sequence — `cand-scout.sh:36-46`, identical both arms:
  `sleep 3`; `tap 2011 900` (ATTACK, line 37); `sleep 2`; `tap 402 740` (card 1,
  line 39); `sleep 2`; `tap 1170 740` (card 2, line 41); `sleep 1`;
  `stamp 1 fgo-anim-start` (line 43); `tap 1560 740` (card 3, executes attack
  animation, line 44); `sleep 28`; `stamp 2 fgo-next-actionable` (line 46).
- Sampler — `cand-scout.sh:34`:
  `bash <workspace>/scripts/wsl-sf-capture.sh -s emulator-5556 -d 70 -o <window>/latency.tsv`
  (200 ms cadence; `dumpsys SurfaceFlinger --latency '<discovered layer>'`,
  layer discovered at `cand-scout.sh:27-30`, third-column `frameReady` dedup).
- Analyzers — `cand-scout.sh:65-66` and `analyze-window.sh:23-24`:
  `<workspace>/scripts/anim-hostbin.py` +
  `<workspace>/scripts/anim-tail-diagnose.py` (the **local patched copies
  with only the `10**12 → 10**15` guard change**, `RESULTS.md:124`). No new
  sampler or analyzer is invented.

**Per arm/window (repeat 4 times in order `baseline1 candidate1 baseline2 candidate2`):**

1. Reboot + deploy + props + launch + trace (this is the "reboot between arms"
   step and also records the on-device hash and PID match):
   ```
   # baseline windows:
   bash <workspace>/scripts/controlled-launch.sh /root/knowngood-libs final-<label> 200
   # candidate windows:
   bash <workspace>/scripts/controlled-launch.sh /root/libs-dczva-correct final-<label> 200
   ```
   Record `logs\controlled-final-<label>.log` (contains `main_hash`, all five
   getprops, `TRACE_PID_MATCH`, heavy counts). `<label>` is the timed-window label.

2. Clear tracing for the timed capture and record final state:
   ```
   /root/Android/Sdk/platform-tools/adb -s emulator-5556 shell setprop berberis.tracing ''
   /root/Android/Sdk/platform-tools/adb -s emulator-5556 shell setprop berberis.flags ''
   /root/Android/Sdk/platform-tools/adb -s emulator-5556 shell sha256sum /system/lib64/libberberis_arm64.so \
     > <workspace>/logs/final-ab/final-<label>.hash.txt
   for p in debug.berberis.translation_mode debug.berberis.gear_threshold \
            debug.berberis.gearup_min_insns berberis.tracing berberis.flags; do
     printf '%s=%s\n' "$p" "$(/root/Android/Sdk/platform-tools/adb -s emulator-5556 shell getprop "$p" | tr -d '\r')"
   done > <workspace>/logs/final-ab/final-<label>.props.txt
   ```

3. Drive FGO to a battle command phase with the Attack button visible (existing
   `profile-drive.sh:10-13` tap/screenshot helpers or equivalent manual
   navigation; no data wipe, no redownload).

4. Run exactly one timed window:
   ```
   bash <workspace>/scripts/cand-scout.sh <label>
   ```
   Outputs in `<workspace>/cand-ab\<label>\`: `latency.tsv`, `marked.tsv`,
   `taps.log`, `capture.log`, `after-anim.png`, `hostbins.md`, `tail.md`.

5. Validate the window (same checks as `run-baseline-windows.sh:61-86` /
   `run-candidate-windows.sh:61-86`):
   ```
   for f in latency.tsv marked.tsv hostbins.md tail.md after-anim.png taps.log capture.log; do
     test -s "<workspace>/cand-ab/<label>/$f" || echo "MISSING <label>/$f"
   done
   grep -qF 'tap #1' <workspace>/cand-ab/<label>/marked.tsv
   grep -qF 'tap #2' <workspace>/cand-ab/<label>/marked.tsv
   ```
   Any failure stops the run; do not continue to the next window.

6. Per-window numbers (re-runs the same two analyzers and prints ANIM/WINDOW/WHOLE
   `n / median / p90 / p99` plus the `p90<=33.3 && n>=500` gate hints):
   ```
   bash <workspace>/scripts/analyze-window.sh <workspace>/cand-ab/<label> \
     | tee <workspace>/logs/final-ab/window-<label>.txt
   ```

**After all four windows — pool and collate (unchanged script):**
```
bash <workspace>/scripts/collate-ab.sh \
  | tee <workspace>/logs/final-ab/collate-console.log
cp <workspace>/logs/ab-collation.md <workspace>/logs/final-ab/ab-collation-final.md
```

**How median / p90 are computed (so the gate is unambiguous):**
- Per window: `analyze-window.sh:82-105` reads `ANIM` rows from `tail.md` and
  `WINDOW`/`WHOLE` from `hostbins.md`; use the marked-animation `ANIM` n / median /
  p90 (not the whole-window-only value).
- Pooled per arm and pooled overall: `collate-ab.sh:114-136` — `n` = sum of
  per-ANIM `n`; pooled `median` = median of per-ANIM medians; pooled `p90` =
  **median of per-ANIM p90s** (median-of-p90s, the analyzer's bootstrap
  aggregate); `>50ms` = n-weighted mean. `collate-ab.sh:288-296` pools the arm
  rows. All values appear in `logs\ab-collation.md` table + per-window detail.

---

## 4. Decision rule (exact, never relaxed)

> **FINAL GATE — PASS iff ALL of the following hold, using ONLY marked-animation
> `frameReady` intervals from the four timed windows
> (`baseline1`, `candidate1`, `baseline2`, `candidate2`):**
> 1. Each arm has **>= 2 valid marked-animation windows**, and **each window has
>    >= 500 valid intervals** (ANIM `n >= 500`; WHOLE dedup `n >= 500`).
> 2. **Every** valid candidate window has marked-animation **p90 <= 33.3 ms**,
>    repeated across **>= 2** marked animations/windows (each-window p90 <= 33.3 ms).
> 3. Candidate **pooled** marked-animation **median <= 33.3 ms AND pooled p90 <= 33.3 ms**.
>
> **Otherwise the verdict is FAIL / NO-CLAIM.** Scout-only, counter-only,
> whole-window-only, single-window, or sub-500-n results **never count**. No
> threshold, floor, or gate is relaxed to manufacture a pass.

`analyze-window.sh:107-123` (per-window `n>=500 && p90<=33.3`) and
`collate-ab.sh:244-275` (>=2 valid windows/arm, `n>=500`/window, each candidate
window pooled p90 <= 33.3) are **necessary but not sufficient**: the collator does
not check the pooled median or print a separate each-window p90 gate line, so
apply condition 3 above explicitly from `logs\final-ab\ab-collation-final.md`
(pooled candidate median and pooled candidate p90 columns) before declaring PASS.

**What to report (in the final write-up, regardless of verdict):**
- Device hashes: baseline `8ebd0090503192898606a950b6709e033774cc9ffec24e60932c4cb193232865`;
  candidate/fixed hash filled from `final-*.hash.txt`; confirm they differ.
- Props used for timing and the reboot/PID-match/engagement evidence paths
  (`logs\controlled-final-*.log`, `logs\engage-fixed-final.summary`).
- Raw paths: `<workspace>/cand-ab\<label>\` for all four labels, plus
  `<workspace>/logs\final-ab\` for hashes/props/window summaries/collation.
- Sample counts: per-window ANIM `n`, WHOLE dedup `n`, and pooled `n` per arm.
- Numbers: per-window median/p90/p99 and pooled median/p90/p99 per arm and
  overall, plus `>50ms` share and whole-window p90 for context.
- Explicit `GATE verdict: PASS | FAIL/NO-CLAIM` with which of conditions 1-3
  failed, and a one-line statement that no stable-30 claim is made on FAIL.

---

## 5. Explicitly OUT of scope

- No Windows / WHPX / native comparison; single renderer only (`-gpu host`,
  `GALLIUM_DRIVER=d3d12`), single AVD (`android11`, `emulator-5556`).
- No cheat, FPS hook, Frida, patching of the game client, or anti-cheat bypass.
- No changes to `<zero-sail-workspace>` (kept at HEAD `84e036d`, no commits, no pushes).
- No source edits **in the user's working fork or any pre-existing source tree**;
  specifically **do not reintroduce h3 / MRS `dczid_el0`** — the fixed configuration
  is all edits except h3 **plus the DC ZVA heavy-decoder bailout**. By explicit
  user authorization dated 2026-12-14 only: one immutable new snapshot from
  `/root/fixed-src` with **exactly four one-hunk changes** implementing a native
  DC ZVA lowering: a `DcZva(rt)` case in
  `src/arm64/heavy_optimizer/decoder_include/berberis/decoder/arm64/decoder.h`,
  a forwarder in that directory's `semantics_player.h`, a declaration in
  `frontend.h`, and four 16-byte zero stores (TBI + align 64 + recovery points)
  in `frontend.cc`; h3 `MRS dczid_el0` stays absent; host-only differential-test
  scaffolding; and one fresh Android device build producing a
  new matched 20-library set in a new directory. All other source files must be
  byte-identical to `/root/fixed-src`; stale sets are excluded from timing. No
  new sampler, analyzer, tap sequence, or gate definition.
- No new sampler, analyzer, tap sequence, or gate definition; reuse the scripts
  cited above verbatim.
- No AVD/adb/app-launch/build action from the document author — this file is
  documentation only. Execution happens later, by the main session, only after
  the fixed build is verified.
- No reuse of the old prototype A/B verdict (heavy bailed 45/45, p90 ~49.97 ms);
  it is archived context only.

---

## 6. Current status

**A/B NOT RUN; AMENDED v2 2026-12-14.** The candidate is a new matched 20-lib
set built from the authorized native-DC-ZVA-lowering snapshot (h3 reverted); it must pass
all Section 1 gates before timing. Heavy-region counts from earlier builds are
engagement evidence only. `AB_ALLOWED` is gated until Section 1 is fully
satisfied; no stable-30 claim and no gate relaxation.
