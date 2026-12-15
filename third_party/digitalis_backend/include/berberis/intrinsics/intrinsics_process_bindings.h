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

// Digitalis flavour: gen_intrinsics.py --public_headers emits
// intrinsics_process_bindings-inl.h with its own `namespace berberis {` and
// `::berberis`-style qualified names, so it must be included at global scope.
// The vendored bp header includes the inl inside
// berberis::intrinsics::bindings, which makes those names resolve to a nested
// berberis::intrinsics::bindings::berberis and fails to compile.

#ifndef DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_PROCESS_BINDINGS_H_
#define DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_PROCESS_BINDINGS_H_

namespace berberis::intrinsics::bindings {

template <auto kFunction>
class FunctionCompareTag;

}  // namespace berberis::intrinsics::bindings

#include "berberis/intrinsics/intrinsics_process_bindings-inl.h"

#endif  // DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_PROCESS_BINDINGS_H_
