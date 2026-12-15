# ARM64 guest for Berberis (our code). Mirrors the upstream per-guest layout
# (decoder, interpreter, runtime_primitives, kernel_api, program_runner) and
# builds against the upstream ARM64 guest_state. See docs/arm64-port.md.
#
# Targets are named bb_<module>_arm64; tests are bb_arm64_<module>_tests.

# ---- guest_abi: our copies of upstream headers come first ----
# guest_params_arch.h: narrow integer results fill the whole of x0.
target_include_directories(bp_libberberis_guest_abi_arm64_headers BEFORE INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/guest_abi/include)

# ---- decoder (header-only) ----
add_library(bb_decoder_arm64 INTERFACE)
target_include_directories(bb_decoder_arm64 INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/decoder/include)

if(NOT ANDROID)  # host tests
add_executable(bb_arm64_decoder_tests decoder/decoder_test.cc)
target_link_libraries(bb_arm64_decoder_tests PRIVATE bb_decoder_arm64 GTest::gtest_main)
add_test(NAME arm64_decoder COMMAND bb_arm64_decoder_tests)
endif()

# ---- runtime_primitives ----
# Ours: UndefinedInsn and synchronous guest signals, PC alignment, the AAPCS64
# virtual call frame. Upstream,
# built against the ARM64 CPUState: the exclusive monitor. The guest-agnostic
# rest (translation cache, host entries, signal queue, function wrappers) is
# upstream's libberberis_runtime_primitives as generated for M1.
add_library(bb_runtime_primitives_arm64 STATIC
  runtime_primitives/interpret_helpers_arm64.cc
  runtime_primitives/checks_arm64.cc
  runtime_primitives/virtual_guest_call_frame_arm64.cc
  runtime_primitives/debug_trace.cc
  runtime_primitives/profile.cc
  ${BB}/runtime_primitives/memory_region_reservation.cc)
target_include_directories(bb_runtime_primitives_arm64 PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/runtime_primitives/include)
target_link_libraries(bb_runtime_primitives_arm64 PUBLIC
  bp_libberberis_runtime_primitives bp_libberberis_runtime_primitives_headers
  bp_libberberis_guest_os_primitives_headers bp_libberberis_guest_state_arm64
  bp_libberberis_base)
# 16-byte compare-and-exchange (exclusive pairs, CASP) inline as cmpxchg16b, as upstream does.
target_compile_options(bb_runtime_primitives_arm64 PUBLIC -mcx16)

# ---- code_gen_lib: host code that wraps guest functions for host callers ----
# Entirely upstream (arm64_to_x86_64 exists there, without a build module).
add_library(bb_code_gen_lib_arm64 STATIC
  ${BB}/code_gen_lib/all_to_x86_64/code_gen_lib.cc
  ${BB}/code_gen_lib/arm64_to_x86_64/gen_wrapper.cc)
target_include_directories(bb_code_gen_lib_arm64 PUBLIC ${BB}/code_gen_lib/arm64_to_all/include)
target_link_libraries(bb_code_gen_lib_arm64 PUBLIC
  bp_libberberis_code_gen_lib_headers bp_libberberis_assembler_headers
  bp_libberberis_calling_conventions_headers bp_libberberis_kernel_api_headers
  bp_libberberis_instrument_headers bp_libberberis_guest_abi_arm64_headers
  bp_libberberis_guest_state_arm64 bp_libberberis_base)

# ---- guest_os_primitives: guest threads, signals, memory map shadow ----
# Upstream's common and "common arch" sources compiled for the ARM64 guest, as
# upstream's per-guest module does, plus ours: arm64 signal frame, sigaction
# and signal delivery, and host-pthread-backed guest threads.
set(BB_GOP ${BB}/guest_os_primitives)
add_library(bb_guest_os_primitives_arm64 STATIC
  guest_os_primitives/guest_signal.cc
  guest_os_primitives/guest_clone.cc
  guest_os_primitives/guest_setjmp.cc
  guest_os_primitives/pc_sampler.cc
  guest_os_primitives/guest_signal_handling.cc
  guest_os_primitives/guest_signal_handling_arch.cc
  guest_os_primitives/gen_syscall_numbers_x86_64.cc
  ${BB_GOP}/guest_map_shadow.cc
  ${BB_GOP}/guest_signal_action.cc
  ${BB_GOP}/guest_thread.cc
  ${BB_GOP}/guest_thread_clone.cc
  ${BB_GOP}/guest_thread_key.cc
  ${BB_GOP}/guest_thread_manager.cc
  ${BB_GOP}/guest_thread_map.cc
  ${BB_GOP}/guest_thread_pthread_create.cc
  ${BB_GOP}/guest_signal_action_arch.cc
  ${BB_GOP}/guest_thread_pthread_create_arch.cc
  ${BB_GOP}/unmap_and_exit_x86_64.S)
# Guest threads get host pthreads and vfork keeps the kernel register state
# (guest_clone.cc); upstream's shared-host-TLS versions stay available under
# new names for the other cases.
set_source_files_properties(${BB_GOP}/guest_thread_clone.cc PROPERTIES
  COMPILE_DEFINITIONS "CloneGuestThread=CloneGuestThreadSharedHostTls")
set_source_files_properties(${BB}/kernel_api/runtime_bridge.cc PROPERTIES
  COMPILE_DEFINITIONS "RunGuestSyscall___NR_exit=RunGuestSyscall___NR_exit_SharedHostTls")
target_include_directories(bb_guest_os_primitives_arm64
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/guest_os_primitives/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/guest_os_primitives ${BB_GOP}
          ${CMAKE_SOURCE_DIR}/third_party/bionic/libc)
target_link_libraries(bb_guest_os_primitives_arm64 PUBLIC bb_runtime_primitives_arm64
  bp_libberberis_guest_os_primitives_headers bp_libberberis_guest_abi_arm64
  bp_libberberis_guest_state_arm64 bp_libberberis_instrument_headers
  bp_libberberis_runtime_headers bp_libberberis_runtime_primitives_headers
  bp_native_bridge_guest_linker_headers bp_libberberis_kernel_api_headers bp_libberberis_base)

# ---- kernel_api: syscalls (docs/arm64-port.md, "Syscalls") ----
# Ours: the entry point, arm64 open flags, and tables generated by upstream's
# generators (tools/build/regen_arm64_syscalls.sh). Upstream, unmodified: the
# guest-independent kernel_api sources (incl. runtime_bridge: signals, clone,
# mmap) and the riscv64 files whose asm-generic ABI (struct stat, epoll_event,
# flock) arm64 shares.
add_library(bb_kernel_api_arm64 STATIC
  kernel_api/syscall_emulation.cc
  kernel_api/open_emulation_arm64.cc
  kernel_api/proc_emulation_arm64.cc
  ${BB}/kernel_api/exec_emulation.cc
  ${BB}/kernel_api/fcntl_emulation.cc
  ${BB}/kernel_api/main_executable_real_path_emulation.cc
  ${BB}/kernel_api/open_emulation.cc
  ${BB}/kernel_api/sys_mman_emulation.cc
  ${BB}/kernel_api/sys_prctl_emulation.cc
  ${BB}/kernel_api/sys_ptrace_emulation.cc
  ${BB}/kernel_api/unistd_emulation.cc
  ${BB}/kernel_api/riscv64/epoll_emulation.cc
  ${BB}/kernel_api/riscv64/syscall_emulation_arch.cc
  ${BB}/kernel_api/runtime_bridge.cc
  ${BB}/kernel_api/sigevent_emulation.cc)
target_include_directories(bb_kernel_api_arm64 PRIVATE ${BB}/kernel_api
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/kernel_api/include)
target_link_libraries(bb_kernel_api_arm64 PUBLIC
  bp_libberberis_kernel_api_headers bb_guest_os_primitives_arm64
  bp_libberberis_guest_state_arm64 bb_runtime_primitives_arm64
  bp_libberberis_instrument_headers bp_libberberis_base)

# ---- interpreter ----
add_library(bb_interpreter_arm64 STATIC
  interpreter/interpreter.cc
  interpreter/interpreter_simd.cc
  interpreter/interpreter_fp.cc
  interpreter/interpreter_crypto.cc
  interpreter/fp_arm64.cc
  interpreter/guest_memory_x86_64.cc)
target_include_directories(bb_interpreter_arm64 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/interpreter/include)
target_link_libraries(bb_interpreter_arm64
  PUBLIC bp_libberberis_guest_state_arm64 bb_decoder_arm64
  PRIVATE bb_kernel_api_arm64
  PUBLIC bb_runtime_primitives_arm64)

if(NOT ANDROID)  # host tests
add_executable(bb_arm64_interpreter_tests interpreter/interpreter_test.cc interpreter/fp_arm64_test.cc)
target_link_libraries(bb_arm64_interpreter_tests PRIVATE bb_interpreter_arm64 bb_runtime_arm64 GTest::gtest_main)
add_test(NAME arm64_interpreter COMMAND bb_arm64_interpreter_tests)
endif()

# ---- lite translator: ARM64 -> x86-64 JIT tier 1 (docs/jit.md) ----
add_library(bb_lite_translator_arm64 STATIC
  lite_translator/lite_translator.cc
  lite_translator/lite_translator_simd.cc
  lite_translator/lite_translator_atomic.cc
  lite_translator/lite_translator_simd_int.cc
  lite_translator/lite_translator_fp.cc
  lite_translator/lite_translate_region.cc
  lite_translator/flags_liveness.cc)
target_include_directories(bb_lite_translator_arm64 PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/lite_translator/include)
target_link_libraries(bb_lite_translator_arm64 PUBLIC
  bb_decoder_arm64 bb_interpreter_arm64 bb_code_gen_lib_arm64 bp_libberberis_assembler
  bp_libberberis_assembler_headers bp_libberberis_guest_state_arm64 bp_libberberis_base)

# ---- heavy optimizer: Digitalis ARM64 -> x86-64 optimizing tier (tier 2) ----
# Ported from DigitalisX64/platform_frameworks_libs_binary_translation
# (android16 a9749e0, Apache-2.0; see INTEGRATION-NOTES.md): the SSA MachineIR
# frontend (heavy_optimizer/), the AOSP decoder it consumes
# (heavy_optimizer/decoder_include/), and the x86_64 backend it lowers through
# (third_party/digitalis_backend/). The decoder/backend include dirs are
# PRIVATE and listed first, so this target sees Digitalis's headers while
# every other target keeps Serein's. Selected at run time by
# BERBERIS_TRANSLATION_MODE=two-gear (runtime/translator.cc); the lite tier
# above is the fallback and the default.
set(BB_DIGITALIS_BACKEND ${CMAKE_SOURCE_DIR}/third_party/digitalis_backend)
set(BB_DIGITALIS_GEN_TOOLS ${BB_DIGITALIS_BACKEND}/gen_tools)
add_library(bb_heavy_optimizer_arm64 STATIC
  heavy_optimizer/frontend.cc
  heavy_optimizer/heavy_optimize_region.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/code.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/code_debug.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/code_emit.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/code_gen.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/context_liveness_analyzer.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/insn_folding.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/liveness_analyzer.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/local_guest_context_optimizer.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/loop_guest_context_optimizer.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/machine_ir_analysis.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/machine_ir_check.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/machine_ir_opt.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/machine_ir_test_corpus.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/place_blocks_before_branch_targets.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/read_flags_optimizer.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/remove_nop_reg_moves.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/rename_copy_uses.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/rename_vregs.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/use_lea_for_copied_adds.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/use_vex_three_operand_forms.cc
  ${BB_DIGITALIS_BACKEND}/common/lifetime_analysis.cc
  ${BB_DIGITALIS_BACKEND}/common/machine_ir_debug.cc
  ${BB_DIGITALIS_BACKEND}/common/machine_ir_opt.cc
  ${BB_DIGITALIS_BACKEND}/common/reg_alloc.cc)
target_include_directories(bb_heavy_optimizer_arm64
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/heavy_optimizer/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/heavy_optimizer/decoder_include
          ${BB_DIGITALIS_BACKEND}/include
          ${CMAKE_CURRENT_SOURCE_DIR}/heavy_optimizer)
target_link_libraries(bb_heavy_optimizer_arm64 PUBLIC
  bp_libberberis_assembler bp_libberberis_assembler_headers bp_libberberis_base
  bp_libberberis_guest_state_arm64 bp_libberberis_code_gen_lib_headers
  bp_libberberis_calling_conventions_headers bp_libberberis_instrument_headers
  bp_libberberis_kernel_api_headers bp_libberberis_runtime_primitives_headers
  bb_runtime_primitives_arm64 bb_code_gen_lib_arm64)
# Digitalis's generated MachineIR emitters reference the code-gen helpers and
# the constants-pool Const<32>/Const<64>::kValue definitions. The ARM64 guest
# must use the arm64 code-gen helpers (LR = x[30], ARM64 ThreadState offsets)
# and compile constants_pool.cc directly on BOTH host and device. Linking the
# riscv64 host code-gen library here duplicated those helpers with incompatible
# ABI (RA = x1, riscv64 offsets), letting the riscv64 variant win at link time
# and corrupting arm64_guest_abi; bb_code_gen_lib_arm64 (linked above) supplies
# the helpers deterministically instead.
target_include_directories(bb_heavy_optimizer_arm64 PRIVATE
  ${CMAKE_SOURCE_DIR}/third_party/berberis/code_gen_lib/arm64_to_all/include)
target_sources(bb_heavy_optimizer_arm64 PRIVATE
  ${CMAKE_SOURCE_DIR}/third_party/berberis/intrinsics/riscv64_to_x86_64/constants_pool.cc)

# Digitalis backend MachineIR headers/sources, generated from its own
# lir_instructions.json (roughly twice the vendored one; the frontend and
# backend use opcodes it lacks). Mirrors the vendored backend genrules,
# with Digitalis's gen_lir.py/gen_lir_lib.py and json inputs.
set(BB_DIGITALIS_GEN ${CMAKE_BINARY_DIR}/gen/digitalis_backend_machine_ir)
set(BB_DIGITALIS_GEN_SRC ${CMAKE_BINARY_DIR}/gen/digitalis_backend_machine_ir_sources)
set(BB_DIGITALIS_LIR_INPUTS
  ${BB_DIGITALIS_BACKEND}/x86_64/lir_instructions.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/machine_ir_intrinsic_binding.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/arm64_to_x86_64/machine_ir_intrinsic_binding.json
  ${CMAKE_SOURCE_DIR}/third_party/berberis/assembler/instructions/insn_def_x86.json
  ${CMAKE_SOURCE_DIR}/third_party/berberis/assembler/instructions/insn_def_x86_64.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_32_or_x86_64/macro_def.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_64/macro_def.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/macro_def.json)
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN}/insn-inl_x86_64.h
         ${BB_DIGITALIS_GEN}/machine_info_x86_64-inl.h
         ${BB_DIGITALIS_GEN}/machine_opcode_x86_64-inl.h
         ${BB_DIGITALIS_GEN}/gen_machine_ir_x86_64-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN}
  COMMAND ${CMAKE_COMMAND} -E env
    "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}:${BB_DIGITALIS_BACKEND}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_BACKEND}/gen_lir.py --headers
    ${BB_DIGITALIS_GEN}/insn-inl_x86_64.h
    ${BB_DIGITALIS_GEN}/machine_info_x86_64-inl.h
    ${BB_DIGITALIS_GEN}/machine_opcode_x86_64-inl.h
    ${BB_DIGITALIS_GEN}/gen_machine_ir_x86_64-inl.h
    ${BB_DIGITALIS_LIR_INPUTS}
  DEPENDS ${BB_DIGITALIS_BACKEND}/gen_lir.py
          ${BB_DIGITALIS_BACKEND}/gen_lir_lib.py
          ${BB_DIGITALIS_LIR_INPUTS}
  COMMENT "gen digitalis backend machine-ir headers")
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_SRC}/gen_code_emit_x86_64.cc
         ${BB_DIGITALIS_GEN_SRC}/gen_code_debug_x86_64.cc
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_SRC}
  COMMAND ${CMAKE_COMMAND} -E env
    "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}:${BB_DIGITALIS_BACKEND}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_BACKEND}/gen_lir.py --sources
    ${BB_DIGITALIS_GEN_SRC}/gen_code_emit_x86_64.cc
    ${BB_DIGITALIS_GEN_SRC}/gen_code_debug_x86_64.cc
    ${BB_DIGITALIS_LIR_INPUTS}
  # Additive shim: keep concrete MachineInsn classes in their own namespace
  # (their names collide with the DeviceInsnInfo tag templates).
  COMMAND ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/patch_generated_sources.py
    ${BB_DIGITALIS_GEN_SRC}/gen_code_emit_x86_64.cc
    ${BB_DIGITALIS_GEN_SRC}/gen_code_debug_x86_64.cc
  DEPENDS ${BB_DIGITALIS_BACKEND}/gen_lir.py
          ${BB_DIGITALIS_BACKEND}/gen_lir_lib.py
          ${BB_DIGITALIS_GEN_TOOLS}/patch_generated_sources.py
          ${BB_DIGITALIS_LIR_INPUTS}
  COMMENT "gen digitalis backend machine-ir sources")
add_custom_target(bb_digitalis_backend_gen DEPENDS
  ${BB_DIGITALIS_GEN}/insn-inl_x86_64.h
  ${BB_DIGITALIS_GEN}/machine_info_x86_64-inl.h
  ${BB_DIGITALIS_GEN}/machine_opcode_x86_64-inl.h
  ${BB_DIGITALIS_GEN}/gen_machine_ir_x86_64-inl.h
  ${BB_DIGITALIS_GEN_SRC}/gen_code_emit_x86_64.cc
  ${BB_DIGITALIS_GEN_SRC}/gen_code_debug_x86_64.cc)
target_include_directories(bb_heavy_optimizer_arm64 PRIVATE ${BB_DIGITALIS_GEN})
target_sources(bb_heavy_optimizer_arm64 PRIVATE
  ${BB_DIGITALIS_GEN_SRC}/gen_code_emit_x86_64.cc
  ${BB_DIGITALIS_GEN_SRC}/gen_code_debug_x86_64.cc
  ${BB_DIGITALIS_BACKEND}/x86_64/code_gen_lib_shim.cc)
add_dependencies(bb_heavy_optimizer_arm64 bb_digitalis_backend_gen)

# Digitalis assembler + device_arch_info generated headers. The Digitalis
# backend headers include berberis/device_arch_info/x86_64/device_arch_info.h,
# which needs its generated inl files and Digitalis's renamed assembler
# headers (berberis/assembler/x86_64.h + x86_32_or_x86_64.h, copied into
# third_party/digitalis_backend/include/). Commands mirror upstream
# assembler/Android.bp and device_arch_info/Android.bp genrules.
set(BB_DIGITALIS_GEN_ASM ${CMAKE_BINARY_DIR}/gen/digitalis_assembler)
set(BB_DIGITALIS_GEN_DAI ${CMAKE_BINARY_DIR}/gen/digitalis_device_arch_info)
set(BB_DIGITALIS_GEN_TOOLS ${BB_DIGITALIS_BACKEND}/gen_tools)
set(BB_DIGITALIS_INSN_DEFS
  ${CMAKE_SOURCE_DIR}/third_party/berberis/assembler/instructions/insn_def_x86.json
  ${CMAKE_SOURCE_DIR}/third_party/berberis/assembler/instructions/insn_def_x86_64.json)
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_32_or_x86_64-inl.h
         ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_64-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_ASM}/berberis/assembler
  COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/gen_asm.py --binary-assembler
    ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_32_or_x86_64-inl.h
    ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_64-inl.h
    ${BB_DIGITALIS_INSN_DEFS}
  DEPENDS ${BB_DIGITALIS_GEN_TOOLS}/gen_asm.py
          ${BB_DIGITALIS_GEN_TOOLS}/asm_defs.py
          ${BB_DIGITALIS_INSN_DEFS}
  COMMENT "gen digitalis assembler headers")
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_32_or_x86_64/device_insn_info-inl.h
         ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/device_insn_info-inl.h
         ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_32_or_x86_64/device_insn_info-inl.h
         ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_64/device_insn_info-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_32_or_x86_64
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_32_or_x86_64
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_64
  COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/gen_device_insn_info.py
    ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_32_or_x86_64/device_insn_info-inl.h
    ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/device_insn_info-inl.h
    ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_32_or_x86_64/device_insn_info-inl.h
    ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_64/device_insn_info-inl.h
    ${BB_DIGITALIS_INSN_DEFS}
    ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_32_or_x86_64/macro_def.json
    ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_64/macro_def.json
  DEPENDS ${BB_DIGITALIS_GEN_TOOLS}/gen_device_insn_info.py
          ${BB_DIGITALIS_GEN_TOOLS}/gen_device_insn_info_lib.py
          ${BB_DIGITALIS_GEN_TOOLS}/asm_defs.py
          ${BB_DIGITALIS_INSN_DEFS}
          ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_32_or_x86_64/macro_def.json
          ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_64/macro_def.json
  COMMENT "gen digitalis device_insn_info headers")
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/machine_reg_class-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64
  COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/gen_reg_class.py
    ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/machine_reg_class-inl.h
    ${BB_DIGITALIS_BACKEND}/device_arch_info/x86_64/reg_class_def.json
  DEPENDS ${BB_DIGITALIS_GEN_TOOLS}/gen_reg_class.py
          ${BB_DIGITALIS_GEN_TOOLS}/gen_reg_class_lib.py
          ${BB_DIGITALIS_BACKEND}/device_arch_info/x86_64/reg_class_def.json
  COMMENT "gen digitalis reg_class header")
add_custom_target(bb_digitalis_gen2 DEPENDS
  ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_32_or_x86_64-inl.h
  ${BB_DIGITALIS_GEN_ASM}/berberis/assembler/gen_assembler_x86_64-inl.h
  ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_32_or_x86_64/device_insn_info-inl.h
  ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/device_insn_info-inl.h
  ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_32_or_x86_64/device_insn_info-inl.h
  ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/all_to_x86_64/device_insn_info-inl.h
  ${BB_DIGITALIS_GEN_DAI}/berberis/device_arch_info/x86_64/machine_reg_class-inl.h)
target_include_directories(bb_heavy_optimizer_arm64 PRIVATE
  ${BB_DIGITALIS_GEN_ASM} ${BB_DIGITALIS_GEN_DAI})
add_dependencies(bb_heavy_optimizer_arm64 bb_digitalis_gen2)

# Digitalis intrinsics generated headers (macro_assembler interface + public
# headers), private to this target: the vendored riscv64 headers target
# generates older variants that lack e.g. MacroAssembler::Assemblers.
# Commands mirror upstream intrinsics/Android.bp genrules
# (libberberis_macro_assembler_gen_headers_riscv64_to_x86_64 and
# libberberis_intrinsics_gen_public_headers_riscv64_to_x86_64).
set(BB_DIGITALIS_GEN_MACRO ${CMAKE_BINARY_DIR}/gen/digitalis_macro_assembler)
set(BB_DIGITALIS_GEN_INTR ${CMAKE_BINARY_DIR}/gen/digitalis_intrinsics_public)
set(BB_DIGITALIS_MACRO_DEFS
  ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_32_or_x86_64/macro_def.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/all_to_x86_64/macro_def.json
  ${BB_DIGITALIS_BACKEND}/intrinsics/macro_def.json)
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_32_or_x86_64/macro_assembler_interface-inl.h
         ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_64/macro_assembler_interface-inl.h
         ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/riscv64_to_x86_64/macro_assembler_interface-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_32_or_x86_64
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_64
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/riscv64_to_x86_64
  COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/gen_asm.py --binary-assembler
    ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_32_or_x86_64/macro_assembler_interface-inl.h
    ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_64/macro_assembler_interface-inl.h
    ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/riscv64_to_x86_64/macro_assembler_interface-inl.h
    ${BB_DIGITALIS_MACRO_DEFS}
  DEPENDS ${BB_DIGITALIS_GEN_TOOLS}/gen_asm.py
          ${BB_DIGITALIS_GEN_TOOLS}/asm_defs.py
          ${BB_DIGITALIS_MACRO_DEFS}
  COMMENT "gen digitalis macro_assembler interface headers")
add_custom_command(
  OUTPUT ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics-inl.h
         ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics_process_bindings-inl.h
         ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/interpreter_intrinsics_hooks-inl.h
         ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/translator_intrinsics_hooks-inl.h
         ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/demultiplexer_intrinsics_hooks-inl.h
         ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/mock_semantics_listener_intrinsics_hooks-inl.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics
  COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=${BB_DIGITALIS_GEN_TOOLS}"
    ${Python3_EXECUTABLE} -B ${BB_DIGITALIS_GEN_TOOLS}/gen_intrinsics.py --public_headers
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics-inl.h
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics_process_bindings-inl.h
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/interpreter_intrinsics_hooks-inl.h
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/translator_intrinsics_hooks-inl.h
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/demultiplexer_intrinsics_hooks-inl.h
    ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/mock_semantics_listener_intrinsics_hooks-inl.h
    ${BB_DIGITALIS_BACKEND}/intrinsics/riscv64_to_all/intrinsic_def.json
    ${BB_DIGITALIS_BACKEND}/intrinsics/machine_ir_intrinsic_binding.json
    ${BB_DIGITALIS_INSN_DEFS}
    ${BB_DIGITALIS_MACRO_DEFS}
  DEPENDS ${BB_DIGITALIS_GEN_TOOLS}/gen_intrinsics.py
          ${BB_DIGITALIS_GEN_TOOLS}/asm_defs.py
          ${BB_DIGITALIS_BACKEND}/intrinsics/riscv64_to_all/intrinsic_def.json
          ${BB_DIGITALIS_BACKEND}/intrinsics/machine_ir_intrinsic_binding.json
          ${BB_DIGITALIS_INSN_DEFS}
          ${BB_DIGITALIS_MACRO_DEFS}
  COMMENT "gen digitalis intrinsics public headers")
add_custom_target(bb_digitalis_gen3 DEPENDS
  ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_32_or_x86_64/macro_assembler_interface-inl.h
  ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/all_to_x86_64/macro_assembler_interface-inl.h
  ${BB_DIGITALIS_GEN_MACRO}/berberis/intrinsics/riscv64_to_x86_64/macro_assembler_interface-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/intrinsics_process_bindings-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/interpreter_intrinsics_hooks-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/translator_intrinsics_hooks-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/demultiplexer_intrinsics_hooks-inl.h
  ${BB_DIGITALIS_GEN_INTR}/berberis/intrinsics/mock_semantics_listener_intrinsics_hooks-inl.h)
target_include_directories(bb_heavy_optimizer_arm64 PRIVATE
  ${BB_DIGITALIS_GEN_MACRO} ${BB_DIGITALIS_GEN_INTR})
add_dependencies(bb_heavy_optimizer_arm64 bb_digitalis_gen3)

# Digitalis intrinsics.h is vendored at
# third_party/digitalis_backend/include/berberis/intrinsics/intrinsics.h
# (generated once by Digitalis's host tool). The overlay include dir above
# precedes the vendored gen_inline dir, so that copy wins on the host and on
# Android; no host tool is needed at configure/build time.

if(ANDROID)
  # Device flavour: cmake/generated/android_x86_64.cmake defines no
  # bp_libberberis_intrinsics_riscv64_headers target (that header target is
  # host-only and pulls a host emitter that cannot run under the NDK). Supply
  # the vendored include dirs directly so the Digitalis heavy tier finds
  # berberis/intrinsics/* headers on device. The vendored generated
  # intrinsics.h is committed in the overlay; no host gen tool is needed.
  target_include_directories(bb_heavy_optimizer_arm64 PRIVATE
    ${CMAKE_SOURCE_DIR}/third_party/berberis/intrinsics/riscv64_to_all/include
    ${CMAKE_SOURCE_DIR}/third_party/berberis/intrinsics/riscv64_to_x86_64/include
    ${CMAKE_SOURCE_DIR}/third_party/berberis/intrinsics/include
    ${CMAKE_SOURCE_DIR}/third_party/berberis/intrinsics/all_to_x86_32_or_x86_64/include
    ${CMAKE_BINARY_DIR}/gen/libberberis_intrinsics_gen_public_headers_riscv64_to_x86_64
    ${CMAKE_BINARY_DIR}/gen/libberberis_verifier_assembler_gen_headers_x86_32
    ${CMAKE_BINARY_DIR}/gen/libberberis_verifier_assembler_gen_headers_x86_64)
  # Code-gen helpers are NOT compiled here -- the vendored Digitalis
  # code_gen_lib_shim.cc resolves them from the existing bb_code_gen_lib_arm64
  # target (now linked directly by bb_heavy_optimizer_arm64), which defines
  # EmitIndirectDispatch / EmitExitGeneratedCode / GenTrampolineAdaptor.
  # constants_pool.cc and the arm64_to_all code_gen_lib include dir are added
  # unconditionally above so host and device share the same ARM64-correct setup.
endif()

if(NOT ANDROID)
  # Shared host intrinsic emitter headers (macro_assembler et al.), as
  # Digitalis's heavy_optimizer/arm64/Android.bp reuses the riscv64 set. The
  # Android flavour defines no such target yet; see INTEGRATION-NOTES.md.
  target_link_libraries(bb_heavy_optimizer_arm64 PUBLIC
    bp_libberberis_intrinsics_riscv64_headers)
  # The generated macro-assembler interface header is not exported by the
  # headers target above (the vendored backend reaches it through its own
  # deps); add its gen dir and depend on its generator explicitly.
  target_include_directories(bb_heavy_optimizer_arm64 PRIVATE
    ${CMAKE_BINARY_DIR}/gen/libberberis_macro_assembler_gen_headers_riscv64_to_x86_64)
  add_dependencies(bb_heavy_optimizer_arm64
    bp_libberberis_macro_assembler_gen_headers_riscv64_to_x86_64)
endif()

# ---- runtime: dispatcher, guest calls, translator front end ----
# Ours: RunGuestCall, translator front end, InitGuestArch, intrinsics state.
# Upstream: the guest-agnostic libberberis_runtime (ExecuteGuest, InitBerberis)
# and the x86-64 host entries, which embed ThreadState offsets and so are
# compiled here against the ARM64 guest state.
add_library(bb_runtime_arm64 STATIC
  runtime/init_guest_arch.cc
  runtime/run_guest_call.cc
  runtime/translator.cc
  intrinsics/init_state.cc
  ${BB}/runtime/runtime_library_x86_64.cc)
target_link_libraries(bb_runtime_arm64 PUBLIC
  bp_libberberis_runtime bp_libberberis_runtime_headers bb_interpreter_arm64
  bb_lite_translator_arm64 bb_heavy_optimizer_arm64
  bb_guest_os_primitives_arm64 bb_kernel_api_arm64 bb_runtime_primitives_arm64
  bb_code_gen_lib_arm64 bp_libberberis_guest_abi_arm64
  bp_libberberis_calling_conventions_headers bp_libberberis_instrument_headers
  bp_libberberis_instrument bp_libberberis_assembler bp_libberberis_guest_state_arm64
  bp_libberberis_base bb_libbase bb_liblog)

# ---- program runner (static executables; see docs/arm64-port.md) ----
add_executable(bb_program_runner_arm64 program_runner/main.cc)
set_target_properties(bb_program_runner_arm64 PROPERTIES OUTPUT_NAME berberis_program_runner_arm64)
target_link_libraries(bb_program_runner_arm64 PRIVATE
  bb_runtime_arm64 bp_libberberis_tinyloader bp_libberberis_guest_state_arm64 bp_libberberis_base)

if(NOT ANDROID)  # host tests
add_executable(bb_arm64_kernel_api_tests kernel_api/syscall_emulation_test.cc
  kernel_api/proc_emulation_test.cc)
target_link_libraries(bb_arm64_kernel_api_tests PRIVATE bb_kernel_api_arm64 bb_runtime_arm64 GTest::gtest_main)
add_test(NAME arm64_kernel_api COMMAND bb_arm64_kernel_api_tests)
endif()

# ---- upstream guest_abi/arm64 unit tests, on our runtime ----
# Argument marshalling, plus host<->guest function wrappers that run small
# guest functions through RunGuestCall and the interpreter. Main and
# InitBerberis as upstream's test_utils/tests_main.cc.
if(NOT ANDROID)  # host tests
add_executable(bb_arm64_guest_abi_tests ${BB}/test_utils/tests_main.cc
  guest_abi/narrow_result_test.cc)
target_link_libraries(bb_arm64_guest_abi_tests PRIVATE
  "$<LINK_LIBRARY:WHOLE_ARCHIVE,bp_libberberis_guest_abi_arm64_unit_tests>"
  bb_runtime_arm64 bp_berberis_test_utils_headers GTest::gtest)
add_test(NAME arm64_guest_abi COMMAND bb_arm64_guest_abi_tests)
endif()

# ==== Device flavour (NDK): NativeBridge library (docs/device.md) ====
if(ANDROID)
  set(BB_TP ${CMAKE_SOURCE_DIR}/third_party)

  # Function wrappers live in an ELF-backed region on bionic, so that
  # unwinders find them: upstream's libberberis_exec_region.so, a library
  # whose .text reserves the region (exec_region/sections.ld). It is loaded
  # from /system/lib64 by absolute path.
  target_sources(bb_runtime_primitives_arm64 PRIVATE
    ${BB}/runtime_primitives/exec_region_elf_backed.cc)
  target_link_libraries(bb_runtime_primitives_arm64 PUBLIC bp_libberberis_tinyloader dl)
  set_target_properties(bp_libberberis_exec_region PROPERTIES OUTPUT_NAME berberis_exec_region)
  target_link_options(bp_libberberis_exec_region PRIVATE
    -Wl,-T,${BB}/exec_region/sections.ld -Wl,-z,max-page-size=16384)

  # libdl_android (platform-only) for linking; the device has the real one.
  add_library(bb_libdl_android_stub SHARED device/libdl_android_stub.c)
  set_target_properties(bb_libdl_android_stub PROPERTIES
    OUTPUT_NAME dl_android LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/link_stubs)

  # Upstream's guest-independent device sources, compiled for the ARM64 guest
  # (as upstream's libberberis_*_riscv64 are), plus our ARM64 pieces.
  add_library(bb_guest_loader_arm64 STATIC
    ${BB}/guest_loader/app_process.cc
    ${BB}/guest_loader/guest_loader.cc
    ${BB}/guest_loader/linker_callbacks.cc
    ${BB}/guest_loader/linker_debug.cc
    guest_loader/guest_loader_arch.cc
    guest_loader/linker_callbacks_arch.cc)
  target_include_directories(bb_guest_loader_arm64 PRIVATE ${BB}/guest_loader ${BB_TP}/bionic/libc)
  target_link_libraries(bb_guest_loader_arm64 PUBLIC
    bp__libberberis_guest_loader_private_headers bp_libberberis_guest_loader_headers
    bp_native_bridge_guest_linker_headers bp_libberberis_proxy_loader
    bp_libberberis_tinyloader bb_kernel_api_arm64 bb_guest_os_primitives_arm64
    bb_runtime_primitives_arm64 bp_libberberis_guest_abi_arm64 bp_libberberis_instrument_headers
    bp_libberberis_base)

  # jni/jni_trampolines.cc: upstream's with RegisterNatives wrapping guest
  # pointers (needed before Android 14).
  add_library(bb_jni_arm64 STATIC
    ${BB}/jni/guest_jni_trampolines.cc
    jni/jni_trampolines.cc)
  add_dependencies(bb_jni_arm64 bp_libberberis_jni_gen_headers)
  target_include_directories(bb_jni_arm64 PRIVATE ${BB}/jni ${BB_GEN}/libberberis_jni_gen_headers)
  target_link_libraries(bb_jni_arm64 PUBLIC
    bb_jni_headers bp_libberberis_jni_headers bp_libberberis_guest_loader_headers
    bp_libberberis_native_bridge_headers bp_libberberis_guest_abi_arm64
    bb_runtime_primitives_arm64 bb_guest_os_primitives_arm64 bp_libberberis_base)

  add_library(bb_native_activity_arm64 STATIC ${BB}/native_activity/native_activity_wrapper.cc)
  target_link_libraries(bb_native_activity_arm64 PUBLIC
    bb_jni_headers bp_libberberis_jni_headers bp_libberberis_native_activity_headers
    bp_libberberis_guest_abi_arm64 bb_runtime_primitives_arm64 bp_libberberis_base android)

  add_library(bb_native_bridge_arm64 STATIC
    ${BB}/native_bridge/native_bridge.cc
    native_bridge/native_bridge_arm64.cc)
  target_include_directories(bb_native_bridge_arm64 PRIVATE
    ${BB}/native_bridge ${BB_TP}/libprocinfo/include)
  target_link_libraries(bb_native_bridge_arm64 PUBLIC
    bb_jni_headers bp_libberberis_native_bridge_headers bp_libberberis_jni_headers
    bp_libberberis_native_activity_headers bp_libberberis_guest_loader_headers
    bp_libberberis_runtime_headers bb_guest_os_primitives_arm64 bp_libberberis_guest_abi_arm64
    bb_libbase bp_libberberis_base)

  # libberberis_arm64.so: the NativeBridge (exports NativeBridgeItf). Proxy
  # libraries link against it and use the runtime's symbols, so the static
  # libraries are linked whole.
  add_library(bb_berberis_arm64 SHARED device/libberberis_arm64.cc)
  set_target_properties(bb_berberis_arm64 PROPERTIES OUTPUT_NAME berberis_arm64)
  target_link_libraries(bb_berberis_arm64 PRIVATE
    "$<LINK_LIBRARY:WHOLE_ARCHIVE,bb_native_bridge_arm64,bb_jni_arm64,bb_native_activity_arm64,bb_guest_loader_arm64,bb_runtime_arm64,bb_guest_os_primitives_arm64,bp_libberberis_guest_state_arm64,bp_libberberis_proxy_loader>"
    bb_libdl_android_stub android log)

  # Host proxy libraries: libberberis_proxy_<lib>.so, loaded by the guest
  # loader when a guest stub library (native_bridge_support) is intercepted.
  # Sources and trampoline tables are native_bridge_support's; they resolve
  # host functions with dlsym, so the host library is linked only where the
  # NDK has it. libvulkan's proxy waits for its generated vulkan_xml header
  # (a Go generator).
  set(BB_NBS_API ${BB_TP}/native_bridge_support/android_api)
  function(bb_arm64_proxy lib)
    cmake_parse_arguments(P "" "" "SRCS;LINK;INCLUDES" ${ARGN})
    set(t bb_proxy_${lib})
    add_library(${t} SHARED ${P_SRCS})
    set_target_properties(${t} PROPERTIES OUTPUT_NAME berberis_proxy_${lib})
    target_include_directories(${t} PRIVATE ${BB_NBS_API}/${lib}/proxy ${P_INCLUDES})
    target_link_libraries(${t} PRIVATE bb_berberis_arm64 bp_libberberis_guest_abi_arm64
      bp_libberberis_proxy_loader_headers bp_libberberis_runtime_primitives_headers
      bp_libberberis_guest_os_primitives_headers bp_libberberis_base_headers
      bp_libberberis_jni_headers bp_libberberis_native_activity_headers
      bb_jni_headers ${P_LINK} log)
    # Some proxies call APIs newer than our minimum (API 30): they become weak
    # references, used only when a guest calls the newer API.
    target_compile_definitions(${t} PRIVATE __ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__)
    target_compile_options(${t} PRIVATE -Wno-unguarded-availability -Wno-unguarded-availability-new)
  endfunction()

  bb_arm64_proxy(libc
    SRCS ${BB_NBS_API}/libc/proxy/cxa_trampolines.cc ${BB_NBS_API}/libc/proxy/libc_translation.cc
         ${BB_NBS_API}/libc/proxy/malloc_translation.cc ${BB_NBS_API}/libc/proxy/pthread_translation.cc
         ${BB_NBS_API}/libc/proxy/setjmp_thunks.cc
         ${BB_NBS_API}/libc/proxy/system_properties_trampolines.cc
         ${BB_NBS_API}/libc/proxy/unistd_thunks.cc
    INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/device/bionic_shims ${BB_TP}/bionic/libc)
  bb_arm64_proxy(libEGL SRCS ${BB_NBS_API}/libEGL/proxy/egl_trampolines.cc
    INCLUDES ${BB_NBS_API}/libEGL/proxy/include LINK EGL)
  bb_arm64_proxy(libGLESv1_CM SRCS ${BB_NBS_API}/libGLESv1_CM/proxy/gles_trampolines.cc
    INCLUDES ${BB_NBS_API}/libEGL/proxy/include LINK GLESv1_CM)
  bb_arm64_proxy(libGLESv2 SRCS ${BB_NBS_API}/libGLESv2/proxy/gles2_trampolines.cc
    INCLUDES ${BB_NBS_API}/libEGL/proxy/include LINK GLESv2)
  bb_arm64_proxy(libGLESv3 SRCS ${BB_NBS_API}/libGLESv3/proxy/gles3_trampolines.cc
    INCLUDES ${BB_NBS_API}/libEGL/proxy/include LINK GLESv3)
  # KHR_debug entry points (glDebugMessageCallbackKHR, ...) are exported by
  # the device's libGLESv2/v3 but not by the NDK's link stubs.
  target_link_options(bb_proxy_libGLESv2 PRIVATE -Wl,-z,undefs)
  target_link_options(bb_proxy_libGLESv3 PRIVATE -Wl,-z,undefs)
  bb_arm64_proxy(libOpenMAXAL SRCS ${BB_NBS_API}/libOpenMAXAL/proxy/maxal_translation.cc LINK OpenMAXAL)
  bb_arm64_proxy(libOpenSLES SRCS ${BB_NBS_API}/libOpenSLES/proxy/sles_trampolines.cc LINK OpenSLES)
  target_compile_options(bb_proxy_libOpenSLES PRIVATE -Wno-deprecated-declarations)
  bb_arm64_proxy(libaaudio SRCS ${BB_NBS_API}/libaaudio/proxy/android_audio_trampolines.cc LINK aaudio)
  bb_arm64_proxy(libamidi SRCS ${BB_NBS_API}/libamidi/proxy/libamidi_trampolines.cc LINK amidi mediandk)
  bb_arm64_proxy(libandroid SRCS ${BB_NBS_API}/libandroid/proxy/libandroid_trampolines.cc LINK android)
  bb_arm64_proxy(libbinder_ndk SRCS ${BB_NBS_API}/libbinder_ndk/proxy/libbinder_ndk_trampolines.cc
    LINK binder_ndk mediandk)
  # libandroid_runtime: private, but guest stubs for it exist (Unity uses
  # it); the one frameworks/base declaration needed comes from a shim header.
  bb_arm64_proxy(libandroid_runtime
    SRCS ${BB_NBS_API}/libandroid_runtime/proxy/android_runtime_trampolines.cc
    INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/device/android_shims)
  target_link_options(bb_proxy_libandroid_runtime PRIVATE -Wl,-z,undefs)
  # Not yet: libcamera2ndk (its struct size checks follow the API 30 headers, the NDK
  # has newer ones), and libvulkan (above).
  bb_arm64_proxy(libjnigraphics SRCS ${BB_NBS_API}/libjnigraphics/proxy/libjnigraphics_trampolines.cc
    LINK jnigraphics android)
  bb_arm64_proxy(libmediandk SRCS ${BB_NBS_API}/libmediandk/proxy/media_trampolines.cc LINK mediandk)
  bb_arm64_proxy(libnativehelper SRCS ${BB_NBS_API}/libnativehelper/proxy/nativehelper_trampolines.cc)
  # Platform functions the device's libc and libnativehelper export but the
  # NDK's link stubs don't (malloc_iterate & co., JNI_CreateJavaVM & co.).
  target_link_options(bb_proxy_libc PRIVATE -Wl,-z,undefs)
  target_link_options(bb_proxy_libnativehelper PRIVATE -Wl,-z,undefs)
  bb_arm64_proxy(libnativewindow SRCS ${BB_NBS_API}/libnativewindow/proxy/nativewindow_trampolines.cc
    LINK nativewindow)
  bb_arm64_proxy(libneuralnetworks SRCS
    ${BB_NBS_API}/libneuralnetworks/proxy/neuralnetworks_trampolines.cc LINK neuralnetworks)
  bb_arm64_proxy(libwebviewchromium_plat_support SRCS
    ${BB_NBS_API}/libwebviewchromium_plat_support/proxy/libwebviewchromium_plat_support_trampolines.cc)
  add_custom_target(bb_arm64_device ALL DEPENDS bb_berberis_arm64 bp_libberberis_exec_region
    bb_proxy_libc bb_proxy_libEGL bb_proxy_libGLESv1_CM bb_proxy_libGLESv2 bb_proxy_libGLESv3
    bb_proxy_libOpenMAXAL bb_proxy_libOpenSLES bb_proxy_libaaudio bb_proxy_libamidi
    bb_proxy_libandroid bb_proxy_libandroid_runtime bb_proxy_libbinder_ndk
    bb_proxy_libjnigraphics bb_proxy_libmediandk bb_proxy_libnativehelper bb_proxy_libnativewindow
    bb_proxy_libneuralnetworks bb_proxy_libwebviewchromium_plat_support)
endif()
