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

// Digitalis flavour of the intrinsics argument tags. The vendored bp copy
// only forward-declares the tags and exposes ArgTraits<...>::arg_info, while
// Digitalis-generated bindings use Binding::kArgInfo directly and a plain
// (non-template) TmpArg. Keep the same ArgInfo shape so HaveInput/HaveOutput
// work via ADL.

#ifndef DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_ARGS_H_
#define DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_ARGS_H_

#include "berberis/device_arch_info/x86_64/device_arch_info.h"

namespace berberis {

struct ArgInfo {
  enum ArgType {
    IN_ARG,
    IN_TMP_ARG,
    OUT_ARG,
    OUT_TMP_ARG,
    IN_OUT_ARG,
    IN_OUT_TMP_ARG,
    TMP_ARG,
    IMM_ARG
  } arg_type;
  const int from = 0;
  const int to = 0;
};

constexpr bool HaveInput(const ArgInfo& arg) {
  return arg.arg_type == ArgInfo::IN_ARG || arg.arg_type == ArgInfo::IN_TMP_ARG ||
         arg.arg_type == ArgInfo::IN_OUT_ARG || arg.arg_type == ArgInfo::IN_OUT_TMP_ARG;
}
constexpr bool HaveOutput(const ArgInfo& arg) {
  return arg.arg_type == ArgInfo::OUT_ARG || arg.arg_type == ArgInfo::OUT_TMP_ARG ||
         arg.arg_type == ArgInfo::IN_OUT_ARG || arg.arg_type == ArgInfo::IN_OUT_TMP_ARG;
}
constexpr bool IsImmediate(const ArgInfo& arg) {
  return arg.arg_type == ArgInfo::IMM_ARG;
}
constexpr bool IsTemporary(const ArgInfo& arg) {
  return arg.arg_type == ArgInfo::TMP_ARG;
}

template <int N, typename RegisterClass = void, typename Usage = void>
class InArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::IN_ARG, N, 0};
};

template <int N, typename RegisterClass = void, typename Usage = void>
class OutArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::OUT_ARG, 0, N};
};

template <int N, typename RegisterClass = void, typename Usage = void>
class OutTmpArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::OUT_TMP_ARG, 0, N};
};

template <int N, int M, typename RegisterClass = void, typename Usage = void>
class InOutArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::IN_OUT_ARG, N, M};
};

template <int N, int M, typename RegisterClass = void, typename Usage = void>
class InOutTmpArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::IN_OUT_TMP_ARG, N, M};
};

template <int N, typename RegisterClass = void, typename Usage = void>
class InTmpArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::IN_TMP_ARG, N, 0};
};

// Digitalis generates ImmArg<N>; the immediate type comes from the operand
// binding, so the extra template parameters remain defaulted.
template <int N, typename ImmType = void, typename ImmediateClass = void>
class ImmArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::IMM_ARG, N, 0};
};

class TmpArg {
 public:
  static constexpr ArgInfo kArgInfo{ArgInfo::TMP_ARG, 0, 0};
};

}  // namespace berberis

#endif  // DIGITALIS_BACKEND_BERBERIS_INTRINSICS_INTRINSICS_ARGS_H_
