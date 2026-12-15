// ARM64 guest translator front end (berberis/runtime/translator.h) and the
// runtime entry points that host entries (runtime/runtime_library_x86_64.cc)
// call into.
//
// TranslateRegion installs the tier selected by BERBERIS_TRANSLATION_MODE:
// "lite" (default, lite translator with interpreter fallback), "two-gear"
// (Digitalis heavy optimizer for hot regions, lite otherwise), or
// "interpret-only" (kEntryInterpret everywhere).

#include "berberis/runtime/translator.h"

#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <cstdio>
#include <unistd.h>

#if defined(__BIONIC__)
#include <sys/system_properties.h>
#endif

#include "berberis/assembler/machine_code.h"
#include "berberis/base/checks.h"
#include "berberis/base/config.h"
#include "berberis/base/logging.h"
#include "berberis/guest_os_primitives/guest_map_shadow.h"
#include "berberis/guest_state/guest_addr.h"
#include "berberis/guest_state/guest_state.h"
#include "berberis/guest_state/guest_state_opaque.h"
#include "berberis/heavy_optimizer/arm64/heavy_optimize_region.h"
#include "berberis/interpreter/arm64/interpreter.h"
#include "berberis/lite_translator/arm64/lite_translate_region.h"
#include "berberis/runtime_primitives/arm64/profile.h"
#include "berberis/runtime_primitives/code_pool.h"
#include "berberis/runtime_primitives/host_code.h"
#include "berberis/runtime_primitives/runtime_library.h"
#include "berberis/runtime_primitives/translation_cache.h"
#include "berberis/runtime_primitives/virtual_guest_call_frame.h"

namespace berberis {

namespace {

constexpr uint8_t kInsnSize = 4;

// Return address for host-to-guest calls (ScopedVirtualGuestCallFrame): when
// guest code returns here, the dispatcher stops. Static host data, so it never
// coincides with a guest address or a wrapped host function. The middle word is
// the address used; neighbours are there for unwinders that look around it.
alignas(4) const uint32_t g_native_bridge_call_guest[] = {
    0xd503201f,  // nop
    0xd503201f,  // nop  <-- stop address
    0xd503201f,  // nop
};

// BERBERIS_TRANSLATION_MODE / debug.berberis.translation_mode (docs/jit.md):
// "lite" (default: lite translator, interpreter fallback), "two-gear" (lite
// first, hot regions geared up to the Digitalis heavy optimizer), or
// "interpret-only".
enum class TranslationMode { kInterpretOnly, kLite, kTwoGear };

TranslationMode GetTranslationMode() {
  static const TranslationMode mode = [] {
    const char* value = getenv("BERBERIS_TRANSLATION_MODE");
#if defined(__BIONIC__)
    char prop[PROP_VALUE_MAX] = {};
    if (__system_property_get("debug.berberis.translation_mode", prop) > 0) {
      value = prop;
    }
#endif
    if (value != nullptr && strcmp(value, "interpret-only") == 0) {
      return TranslationMode::kInterpretOnly;
    }
    if (value != nullptr && strcmp(value, "two-gear") == 0) {
      return TranslationMode::kTwoGear;
    }
    return TranslationMode::kLite;
  }();
  return mode;
}

bool LiteTranslationEnabled() { return GetTranslationMode() != TranslationMode::kInterpretOnly; }

bool TwoGearEnabled() { return GetTranslationMode() == TranslationMode::kTwoGear; }

// BERBERIS_GEAR_THRESHOLD / debug.berberis.gear_threshold: lite region-entry
// count at which two-gear mode gears a region up (default: upstream's
// config::kGearSwitchThreshold). Measurement knob for A/B sweeps.
uint32_t GetGearThreshold() {
  static const uint32_t threshold = [] {
    const char* value = getenv("BERBERIS_GEAR_THRESHOLD");
#if defined(__BIONIC__)
    char prop[PROP_VALUE_MAX] = {};
    if (__system_property_get("debug.berberis.gear_threshold", prop) > 0) {
      value = prop;
    }
#endif
    if (value != nullptr) {
      char* end = nullptr;
      unsigned long parsed = strtoul(value, &end, 10);
      if (end != value && (*end == '\0' || *end == '\n')) {
        // Cmpl + kAbove is an unsigned compare; clamp so an absurd env value
        // cannot diverge from upstream's signed threshold compare.
        return static_cast<uint32_t>(std::min(parsed, static_cast<unsigned long>(INT32_MAX)));
      }
    }
    return config::kGearSwitchThreshold;
  }();
  return threshold;
}

// BERBERIS_GEARUP_MIN_INSNS / debug.berberis.gearup_min_insns: minimum region
// length (guest instructions) worth gearing up to the heavy optimizer
// (Digitalis default: 20; smaller regions stay lite, see there).
size_t GetGearUpMinInsns() {
  static const size_t min_insns = [] {
    const char* value = getenv("BERBERIS_GEARUP_MIN_INSNS");
#if defined(__BIONIC__)
    char prop[PROP_VALUE_MAX] = {};
    if (__system_property_get("debug.berberis.gearup_min_insns", prop) > 0) {
      value = prop;
    }
#endif
    if (value != nullptr) {
      char* end = nullptr;
      unsigned long parsed = strtoul(value, &end, 10);
      if (end != value && (*end == '\0' || *end == '\n')) {
        return static_cast<size_t>(parsed);
      }
    }
    return size_t{20};
  }();
  return min_insns;
}

// BERBERIS_PERF_MAP=<dir> (host, for `perf`; docs/jit.md "Profiling"):
// names each translated region in /tmp/perf-<pid>.map and writes its host
// code to <dir>/<guest pc>.bin for disassembly.
void RecordRegionForPerf(GuestAddr pc, HostCodeAddr code, size_t size) {
  static const char* dir = getenv("BERBERIS_PERF_MAP");
  if (!dir) {
    return;
  }
  char path[512];
  snprintf(path, sizeof(path), "/tmp/perf-%d.map", getpid());
  if (FILE* f = fopen(path, "ae")) {
    fprintf(f, "%lx %zx guest_%lx\n", static_cast<unsigned long>(code), size,
            static_cast<unsigned long>(pc));
    fclose(f);
  }
  snprintf(path, sizeof(path), "%s/%lx.bin", dir, static_cast<unsigned long>(pc));
  if (FILE* f = fopen(path, "we")) {
    fwrite(reinterpret_cast<const void*>(code), 1, size, f);
    fclose(f);
  }
}

void TranslateRegion(GuestAddr pc, bool gear_up) {
  TranslationCache* cache = TranslationCache::GetInstance();

  // Second gear (two-gear mode only): lock only a lite-translated entry for
  // re-translation. First gear always translates immediately (threshold 0);
  // the hotness counter then lives in the generated lite code.
  GuestCodeEntry* entry = gear_up ? cache->LockForGearUpTranslation(pc)
                                  : cache->AddAndLockForTranslation(pc, 0);
  if (!entry) {
    // Another thread is translating, already geared up, or pc already has an
    // entry.
    return;
  }

  GuestMapShadow* map_shadow = GuestMapShadow::GetInstance();
  if (!map_shadow->IsExecutable(pc, kInsnSize)) {
    cache->SetTranslatedAndUnlock(
        pc, entry, kInsnSize, GuestCodeEntry::Kind::kSpecialHandler, {kEntryNoExec, 0});
    return;
  }

  // A misaligned PC faults in the interpreter.
  if (LiteTranslationEnabled() && (pc & (kInsnSize - 1)) == 0) {
    auto [is_exec, exec_size] = map_shadow->GetExecutableRegionSize(pc, config::kGuestPageSize);
    CHECK(is_exec);

    if (gear_up) {
      // Hot region gearing up: try the Digitalis heavy optimizer first. A
      // bailed frontend (unsupported instruction) falls back to the lite
      // install below, without the entry counter, so the region settles on
      // the lite tier for good instead of re-attempting gear-up. A partially
      // translated prefix is still installed when it captured an in-region
      // loop back-edge (the hot loop is fully inside it); a fully translated
      // region must clear the minimum-length gate, below which the heavy
      // tier's global passes cannot recoup their overhead (Digitalis).
      MachineCode machine_code;
      bool has_in_region_backedge = false;
      auto [stop_pc, success, number_of_instructions] = HeavyOptimizeRegion(
          pc, &machine_code, {.end_pc = pc + exec_size}, &has_in_region_backedge);
      const bool install_heavy =
          success ? number_of_instructions >= GetGearUpMinInsns()
                  : has_in_region_backedge && stop_pc > pc;
      if (install_heavy) {
        if (HostCodeAddr host_code = GetDefaultCodePoolInstance()->Add(&machine_code);
            host_code != kNullHostCodeAddr) {
          RecordRegionForPerf(pc, host_code, machine_code.install_size());
          cache->SetTranslatedAndUnlock(pc,
                                        entry,
                                        stop_pc - pc,
                                        GuestCodeEntry::Kind::kHeavyOptimized,
                                        {host_code, machine_code.install_size()});
          return;
        }
      }
    }

    // First gear (with the two-gear entry counter) or gear-up fallback
    // (settled lite, no counter).
    arm64::LiteTranslateParams counter_params;
    const arm64::LiteTranslateParams* params = nullptr;
    if (TwoGearEnabled() && !gear_up) {
      counter_params.counter_location = &entry->invocation_counter;
      counter_params.counter_threshold = GetGearThreshold();
      params = &counter_params;
    }
    MachineCode machine_code;
    arm64::LiteTranslator::LoopPlan plan;
    auto [success, stop_pc] =
        arm64::TryLiteTranslateRegion(pc, pc + exec_size, &machine_code, nullptr, &plan, params);
    // A region that branches back to its start: translate it again with the
    // loop plan, so that loop keeps its registers (docs/jit.md).
    std::unique_ptr<MachineCode> looped;
    if (success && plan.has_backedge && !plan.conflict) {
      looped = std::make_unique<MachineCode>();
      auto [success2, stop_pc2] =
          arm64::TryLiteTranslateRegion(pc, pc + exec_size, looped.get(), &plan, nullptr, params);
      if (!success2 || stop_pc2 != stop_pc) {
        looped.reset();
      }
    }
    MachineCode* code = looped ? looped.get() : &machine_code;
    if (success) {
      HostCodeAddr host_code = GetDefaultCodePoolInstance()->Add(code);
      RecordRegionForPerf(pc, host_code, code->install_size());
      cache->SetTranslatedAndUnlock(pc,
                                    entry,
                                    stop_pc - pc,
                                    GuestCodeEntry::Kind::kLiteTranslated,
                                    {host_code, code->install_size()});
      return;
    }
  }

  cache->SetTranslatedAndUnlock(
      pc, entry, kInsnSize, GuestCodeEntry::Kind::kInterpreted, {kEntryInterpret, 0});
}

}  // namespace

void InitTranslator() {
  InitVirtualGuestCallFrameReturnAddress(ToGuestAddr(g_native_bridge_call_guest + 1));
  InitInterpreter();
}

// The functions below are called directly from host entry code, without PLT.
// Keep them hidden so the symbols can't be preempted (as upstream).

extern "C" __attribute__((used, __visibility__("hidden"))) void berberis_HandleNotTranslated(
    ThreadState* state) {
  TranslateRegion(state->cpu.insn_addr, /*gear_up=*/false);
}

// The interpret entry keeps interpreting while the next instruction would
// come back here anyway: its translation cache entry is kEntryInterpret (an
// entry also means the page was executable, and mmap/mprotect invalidate
// entries), no signal is pending, and the run is short enough that the
// dispatcher still gets control regularly. Any other entry, including "not
// translated yet", goes back to the dispatcher, so translatable code after an
// interpret-only instruction (e.g. a memset loop after DC ZVA) gets
// translated instead of interpreted.
constexpr unsigned kMaxRunLength = 256;

extern "C" __attribute__((used, __visibility__("hidden"))) void berberis_HandleInterpret(
    ThreadState* state) {
  TranslationCache* cache = TranslationCache::GetInstance();
  const bool profile = arm64::ProfileEnabled();
  for (unsigned i = 0; i < kMaxRunLength; i++) {
    if (profile) {
      arm64::CountInterpretedInsn(state->cpu.insn_addr);
    }
    InsnResult result = InterpretInsn(state);
    if (result == InsnResult::kStop || ArePendingSignalsPresent(*state)) {
      return;
    }
    if (cache->GetHostCodePtr(state->cpu.insn_addr)->load() != kEntryInterpret) {
      return;
    }
  }
}

extern "C" __attribute__((used, __visibility__("hidden"))) const void* berberis_GetDispatchAddress(
    ThreadState* state) {
  CHECK(state);
  if (ArePendingSignalsPresent(*state)) {
    return AsHostCode(kEntryExitGeneratedCode);
  }
  return AsHostCode(TranslationCache::GetInstance()->GetHostCodePtr(state->cpu.insn_addr)->load());
}

extern "C" __attribute__((used, __visibility__("hidden"))) void
berberis_HandleLiteCounterThresholdReached(ThreadState* state) {
  // Only reachable in two-gear mode: the entry counter is only emitted when
  // the dispatcher installs a first-gear lite region in that mode.
  if (!TwoGearEnabled()) {
    LOG_ALWAYS_FATAL("unexpected lite translator counter in interpret-only mode");
  }
  TranslateRegion(state->cpu.insn_addr, /*gear_up=*/true);
}

}  // namespace berberis
