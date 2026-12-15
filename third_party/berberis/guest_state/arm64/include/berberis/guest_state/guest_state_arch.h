/*
 * Copyright (C) 2018 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef BERBERIS_GUEST_STATE_GUEST_STATE_ARCH_H_
#define BERBERIS_GUEST_STATE_GUEST_STATE_ARCH_H_

#include <array>
#include <atomic>

#include "berberis/base/config.h"
#include "berberis/guest_state/guest_addr.h"
#include "berberis/guest_state/guest_state_opaque.h"
#include "native_bridge_support/arm64/guest_state/guest_state_cpu_state.h"

namespace berberis {

// Guest CPU state + interface to access guest memory.
struct ThreadState {
  CPUState cpu;

  // Guest thread pointer.
  GuestThread* thread;

  // Guest TLS pointer.
  // It can be read using MRC instruction.
  // Statically linked ARM executable initializes it by set_tls syscall.
  // For PIC objects, InitThreadState sets it either to host TLS or to (stub) thread-id.
  // TODO(b/36890513): guest should have its own TLS area for PIC objects too.
  GuestAddr tls;

  // Keep pending signals status here for fast checking in generated code.
  // TODO(b/28058920): move to GuestThread!
  std::atomic_uint_least8_t pending_signals_status;

  GuestThreadResidence residence;

  // Arbitrary per-thread data added by instrumentation.
  void* instrument_data;

  // Point to the guest thread memory start position.
  void* thread_state_storage;

  // Scratch area for intrinsics emitted by the heavy optimizing tier
  // (Digitalis). Appended at the end so existing member offsets are unchanged.
  alignas(config::kScratchAreaAlign) uint8_t intrinsics_scratch_area[config::kScratchAreaSize];
};

inline constexpr unsigned kNumGuestRegs = std::size(CPUState{}.x);
inline constexpr unsigned kNumGuestSimdRegs = std::size(CPUState{}.v);

inline constexpr unsigned kGuestCacheLineSize = 64;

// Mask selecting the four NZCV bits within cpu.flags (== 0xC101 on x86_64),
// and ARM FCMP result encodings (upstream guest_state_arch.h; the Digitalis
// heavy frontend uses these).
inline constexpr uint16_t kFlagsNZCVMask =
    static_cast<uint16_t>(CPUState::kFlagNegative | CPUState::kFlagZero | CPUState::kFlagCarry |
                          CPUState::kFlagOverflow);
inline constexpr uint16_t kFlagsFpGreater = CPUState::kFlagCarry;
inline constexpr uint16_t kFlagsFpLess = CPUState::kFlagNegative;
inline constexpr uint16_t kFlagsFpEqual = CPUState::kFlagZero | CPUState::kFlagCarry;
inline constexpr uint16_t kFlagsFpUnordered = CPUState::kFlagCarry | CPUState::kFlagOverflow;
}  // namespace berberis

#endif  // BERBERIS_GUEST_STATE_GUEST_STATE_ARCH_H_
