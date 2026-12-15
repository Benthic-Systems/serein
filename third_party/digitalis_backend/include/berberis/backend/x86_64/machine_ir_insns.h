/*
 * Copyright (C) 2026 utzcoz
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

// The LIR generator emits concrete MachineInsn classes (AdclRegReg, ...) with
// the same names as the generated DeviceInsnInfo tag templates. Keep the
// concrete classes in their own namespace so both sets can coexist; generated
// out-of-line method definitions are qualified with machine_ir_insns::.

#ifndef DIGITALIS_BACKEND_BERBERIS_BACKEND_X86_64_MACHINE_IR_INSNS_H_
#define DIGITALIS_BACKEND_BERBERIS_BACKEND_X86_64_MACHINE_IR_INSNS_H_

#include "berberis/backend/x86_64/machine_ir.h"

namespace berberis {
namespace x86_64 {
namespace machine_ir_insns {

#include "gen_machine_ir_x86_64-inl.h"  // NOLINT generated file!
#include "insn-inl_x86_64.h"            // NOLINT generated file!

}  // namespace machine_ir_insns
}  // namespace x86_64
}  // namespace berberis

#endif  // DIGITALIS_BACKEND_BERBERIS_BACKEND_X86_64_MACHINE_IR_INSNS_H_
