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

// Digitalis's generated MachineIR emitters call EmitExitGeneratedCode and
// EmitIndirectDispatch through its renamed assembler (x86_32_or_x86_64 base),
// while the vendored code_gen_lib defines them for x86_32_and_x86_64. The two
// assembler Register types are one-byte value types with the same layout, so
// forward the physical register index to the existing implementations.

#include "berberis/assembler/x86_64.h"

namespace berberis {
namespace shim_old {

void EmitExitGeneratedCode(void* as, unsigned char reg)
    asm("_ZN8berberis21EmitExitGeneratedCodeEPNS_6x86_649AssemblerENS_17x86_32_and_x86_649AssemblerIS1_E8RegisterE");
void EmitIndirectDispatch(void* as, unsigned char reg)
    asm("_ZN8berberis20EmitIndirectDispatchEPNS_6x86_649AssemblerENS_17x86_32_and_x86_649AssemblerIS1_E8RegisterE");

}  // namespace shim_old

void EmitExitGeneratedCode(x86_64::Assembler* as, x86_64::Assembler::Register target) {
  shim_old::EmitExitGeneratedCode(as, target.GetPhysicalIndex());
}

void EmitIndirectDispatch(x86_64::Assembler* as, x86_64::Assembler::Register target) {
  shim_old::EmitIndirectDispatch(as, target.GetPhysicalIndex());
}

}  // namespace berberis
