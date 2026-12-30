#include "driver/driver.h"

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "checking/checking.h"
#include "codegen/bsd/bsd.h"
#include "codegen/codegen.h"
#include "codegen/darwin/darwin.h"
#include "codegen/elf64/elf64_arch.h"
#include "codegen/internal/internal.h"
#include "codegen/uefi/uefi.h"
#include "codegen/wasm/wasm.h"
#include "codegen/wasm_next/wasm_next.h"
#include "codegen/win32/win32.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include "verify/verify.h"

static bool has_export(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        if (LIST_AT(program->functions, Function, index)->is_exported) {
            return true;
        }
    }
    for (int index = 0; index < program->globals.count; index++) {
        if (LIST_AT(program->globals, GlobalVariable, index)->is_exported) {
            return true;
        }
    }
    return false;
}

CompiledProgram compile_source(const char *source_path, const char *text, size_t length, Target target, TargetCPU cpu, bool check_only,
                               const char *dll_name, const char *shared_name, int window_program, bool optimize,
                               bool zen3, bool object, bool use_encoder, bool keep_assembly, bool trace_inputs, bool verify_before_build) {
    CompiledProgram result = {0};
    LoadedProgram loaded = load_program(source_path, text, length, target, cpu, check_only || dll_name != NULL || object,
                                        trace_inputs ? &result.inputs : NULL);
    if (diagnostic_count > 0) {
        exit(1);
    }
    check_program(loaded.program, !loaded.is_module && dll_name == NULL && !object);
    for (int index = 0; index < loaded.program->helper_units.count; index++) {
        const AsmUnit *unit = LIST_AT(loaded.program->helper_units, AsmUnit, index);
        bool exists = false;
        for (int existing = 0; existing < loaded.units.count; existing++) {
            if (strcmp(LIST_AT(loaded.units, AsmUnit, existing)->origin, unit->origin) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            arena_list_push(&loaded.units, (void *)unit);
        }
    }
    if (diagnostic_count > 0) {
        exit(1);
    }
    if (verify_before_build) {
        if (verify_program(loaded.program, false) != 0) {
            exit(1);
        }
    }
    if (window_program != 0) {
        loaded.program->is_window_program = window_program > 0;
    }
    loaded.program->optimize = optimize;
    loaded.program->zen3 = zen3;
    if (!check_only && optimize) {
        verify_elide_bounds(loaded.program, verify_before_build);
        optimize_program(loaded.program);
    }
    bool has_dll_main = dll_name != NULL && check_dll_main(loaded.program);
    if (dll_name != NULL && !has_dll_main && !has_export(loaded.program)) {
        diagnostic_source_path = source_path;
        compile_error(1, 1, "a DLL needs an export or a DllMain entry point");
    }
    if (object && (!has_export(loaded.program) || loaded.program->is_window_program)) {
        diagnostic_source_path = source_path;
        compile_error(1, 1, "an object needs an export and cannot set a program subsystem");
    }
    if (check_only) {
        return result;
    }
    if (target == TARGET_WASIP2) {
        TextBuffer wasm = emit_wasip2_program(loaded.program);
        if (wasm.data == NULL) {
            fatal_error("WASI Preview 2 backend cannot lower this program");
        }
        result.binary = wasm.data;
        result.binary_length = wasm.length;
        return result;
    }
    if (cpu == TARGET_CPU_WASM64) {
        TextBuffer wasm = emit_wasm64_program(loaded.program);
        if (wasm.data == NULL) {
            fatal_error("WebAssembly Memory64 backend cannot lower this program");
        }
        result.binary = wasm.data;
        result.binary_length = wasm.length;
        return result;
    }
    if (cpu == TARGET_CPU_WASM32) {
        TextBuffer wasm = emit_wasm_program(loaded.program);
        if (wasm.data == NULL) {
            fatal_error("WebAssembly backend cannot lower this program");
        }
        result.binary = wasm.data;
        result.binary_length = wasm.length;
        return result;
    }
    if (cpu == TARGET_CPU_LOONG64) {
        TextBuffer elf = emit_loong64_program(loaded.program, object && shared_name == NULL, shared_name);
        if (elf.data == NULL) {
            fatal_error("Linux LoongArch64 backend cannot lower this program");
        }
        result.binary = elf.data;
        result.binary_length = elf.length;
        if (object || shared_name != NULL) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
    if (cpu == TARGET_CPU_S390X) {
        TextBuffer elf = emit_s390x_program(loaded.program, object && shared_name == NULL, shared_name);
        if (elf.data == NULL) {
            fatal_error("Linux s390x backend cannot lower this program");
        }
        result.binary = elf.data;
        result.binary_length = elf.length;
        if (object || shared_name != NULL) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
    if (cpu == TARGET_CPU_PPC64 || cpu == TARGET_CPU_PPC64LE) {
        TextBuffer elf = emit_ppc64_program(loaded.program, cpu == TARGET_CPU_PPC64LE, object && shared_name == NULL, shared_name);
        if (elf.data == NULL) {
            fatal_error("Linux PowerPC64 backend cannot lower this program");
        }
        result.binary = elf.data;
        result.binary_length = elf.length;
        if (object || shared_name != NULL) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
    if (cpu == TARGET_CPU_MIPS64 || cpu == TARGET_CPU_MIPS64LE) {
        TextBuffer elf = emit_mips64_program(loaded.program, cpu == TARGET_CPU_MIPS64LE, object && shared_name == NULL, shared_name);
        if (elf.data == NULL) {
            fatal_error("Linux MIPS64 backend cannot lower this program");
        }
        result.binary = elf.data;
        result.binary_length = elf.length;
        if (object || shared_name != NULL) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
    if (cpu == TARGET_CPU_SPARC64) {
        TextBuffer elf = emit_sparc64_program(loaded.program, object && shared_name == NULL, shared_name);
        if (elf.data == NULL) {
            fatal_error("Linux SPARC64 backend cannot lower this program");
        }
        result.binary = elf.data;
        result.binary_length = elf.length;
        if (object || shared_name != NULL) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
    if (target == TARGET_WINDOWS && cpu == TARGET_CPU_ARM64) {
#ifdef RAZUM_ARM64_ENCODER
        loaded.program->arm64_sync_output = !runs_on_one_thread(loaded.program, dll_name != NULL, false);
        const Program *runtime = load_linux_runtime(loaded.program);
        const char **listing = keep_assembly || !use_encoder ? &result.assembly : NULL;
        TextBuffer pe = emit_winarm64_full_program(loaded.program, dll_name, runtime, &loaded.units, listing);
#else
        TextBuffer pe = emit_winarm64_program(loaded.program, dll_name);
#endif
        if (pe.data == NULL) {
            fatal_error("Windows ARM64 backend cannot lower this program");
        }
        result.binary = pe.data;
        result.binary_length = pe.length;
        if (dll_name != NULL) {
            result.definitions = emit_def_file(loaded.program, dll_name);
            result.header = emit_c_header(loaded.program, true, cpu);
        }
        return result;
    }
#ifdef RAZUM_LINUX32_ENCODER
    if (target == TARGET_WINDOWS && cpu == TARGET_CPU_I386) {
        const Program *runtime = load_linux_runtime(loaded.program);
        const char **listing = keep_assembly || !use_encoder ? &result.assembly : NULL;
        TextBuffer pe = emit_win32_full_program(loaded.program, dll_name, runtime, &loaded.units, listing);
        if (pe.data == NULL) {
            fatal_error("Windows 32-bit (windows-386) backend cannot lower this program");
        }
        result.binary = pe.data;
        result.binary_length = pe.length;
        if (dll_name != NULL) {
            result.definitions = emit_def_file(loaded.program, dll_name);
            result.header = emit_c_header(loaded.program, true, cpu);
        }
        return result;
    }
    if (is_linux_like(target) && linux32_cpu(cpu)) {
        if (!is_linux_like(target) || zen3 || dll_name != NULL ||
            loaded.program->is_window_program || loaded.units.count != 0) {
            fatal_error("Linux32 targets require native Linux output with default CPU tuning");
        }
        const Program *runtime = load_linux_runtime(loaded.program);
        const char **listing = keep_assembly || !use_encoder ? &result.assembly : NULL;
        TextBuffer binary = object ? emit_linux32_library(loaded.program, cpu, shared_name, runtime, NULL, listing) :
                            emit_internal_program(loaded.program, cpu, runtime, NULL, listing);
        if (binary.data == NULL) {
            fatal_error("Rasm's Linux32 backend cannot lower this program");
        }
        if (use_encoder) {
            result.binary = binary.data;
            result.binary_length = binary.length;
        }
        if (object) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
    }
#endif
    if (cpu == TARGET_CPU_ARM64) {
#ifdef RAZUM_ARM64_ENCODER
        loaded.program->arm64_sync_output = !runs_on_one_thread(loaded.program, object, false);
        const Program *runtime = load_linux_runtime(loaded.program);
        const char **listing = keep_assembly || !use_encoder ? &result.assembly : NULL;
        TextBuffer arm64 = target == TARGET_UEFI ? emit_uefi_arm64_program(loaded.program, runtime, &loaded.units, listing) :
                           is_bsd_target(target) ? emit_bsd_arm64_program(loaded.program, shared_name, runtime, &loaded.units, listing) :
                           is_apple_target(target) ? emit_darwin_arm64_program(loaded.program, shared_name, runtime, &loaded.units, listing) :
                           object ? emit_arm64_library(loaded.program, shared_name, runtime, &loaded.units, listing) :
                           emit_internal_program(loaded.program, cpu, runtime, &loaded.units, listing);
        if (arm64.data == NULL) {
            fatal_error("Rasm's ARM64 backend cannot lower this program yet");
        }
        if (use_encoder) {
            result.binary = arm64.data;
            result.binary_length = arm64.length;
        }
        for (int index = 0; index < loaded.units.count; index++) {
            const AsmUnit *unit = LIST_AT(loaded.units, AsmUnit, index);
            if (strncmp(unit->origin, "<rzc>/", 6) != 0) {
                AssemblyInclude *input = arena_alloc(sizeof *input);
                *input = (AssemblyInclude){unit->origin, unit->text, strlen(unit->text)};
                list_push(&result.assembly_inputs, input);
            }
        }
        if (object) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
#else
        fatal_error("this compiler build does not include the Linux ARM64 encoder");
#endif
    }
    if (cpu == TARGET_CPU_RISCV64) {
#ifdef RAZUM_RISCV64_ENCODER
        loaded.program->arm64_sync_output = !runs_on_one_thread(loaded.program, object, false);
        const Program *runtime = load_linux_runtime(loaded.program);
        const char **listing = keep_assembly || !use_encoder ? &result.assembly : NULL;
        TextBuffer riscv64 = is_bsd_target(target) ? emit_bsd_riscv64_program(loaded.program, shared_name, runtime, &loaded.units, listing) :
                             object ? emit_riscv64_library(loaded.program, shared_name, runtime, &loaded.units, listing) :
                             emit_internal_program(loaded.program, cpu, runtime, &loaded.units, listing);
        if (riscv64.data == NULL) {
            fatal_error("Rasm's Linux RISC-V backend cannot lower this program yet");
        }
        if (use_encoder) {
            result.binary = riscv64.data;
            result.binary_length = riscv64.length;
        }
        if (object) {
            result.header = emit_c_header(loaded.program, false, cpu);
        }
        return result;
#else
        fatal_error("this compiler build does not include the Linux RISC-V encoder");
#endif
    }
    TextBuffer binary = {0};
#ifdef RAZUM_INTERNAL_ENCODER
    if (use_encoder && !object && dll_name == NULL && !is_posix_libc_target(target) && target != TARGET_UEFI) {
        binary = emit_internal_program(loaded.program, cpu, NULL, NULL, NULL);
        if (binary.data != NULL && !keep_assembly) {
            result.binary = binary.data;
            result.binary_length = binary.length;
            return result;
        }
    }
#endif
    mark_used_functions(loaded.program);
    result.assembly = emit_program(loaded.program, &loaded.units, dll_name, shared_name, has_dll_main, object,
                                   keep_assembly, use_encoder && binary.data == NULL ? &binary : NULL, &result.assembly_inputs);
    if (binary.data != NULL) {
        TextBuffer *inputs = result.inputs.length == 0 ? NULL : &result.inputs;
        for (int index = 0; index < result.assembly_inputs.count; index++) {
            const AssemblyInclude *input = LIST_AT(result.assembly_inputs, AssemblyInclude, index);
            record_input(&inputs, 'F', input->path, input->text, input->length);
        }
        if (inputs == NULL) {
            result.inputs.length = 0;
        }
        result.binary = binary.data;
        result.binary_length = binary.length;
        if (dll_name != NULL) {
            result.definitions = emit_def_file(loaded.program, dll_name);
        }
        if (dll_name != NULL || object) {
            result.header = emit_c_header(loaded.program, !object, cpu);
        }
        return result;
    }
    result.inputs.length = 0;
    if (dll_name != NULL) {
        result.definitions = emit_def_file(loaded.program, dll_name);
    }
    if (dll_name != NULL || object) {
        result.header = emit_c_header(loaded.program, !object, cpu);
    }
    return result;
}
