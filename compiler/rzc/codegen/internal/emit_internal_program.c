#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdlib.h>

#include "checking/checking.h"
#include "common/diagnostics.h"

TextBuffer emit_internal_program(const Program *program, TargetCPU cpu, const Program *runtime, const PointerList *units, const char **listing) {
    if (program->is_window_program) {
        return (TextBuffer){0};
    }
    InternalProgram lowered = {.label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
                               .windows = program->target == TARGET_WINDOWS, .android = program->target == TARGET_ANDROID,
                               .cpu = cpu, .arm64_sync_output = program->arm64_sync_output, .runtime_libraries = runtime};
    lowered.source_program = program;
    int first_label = 0;
    if (listing != NULL) {
        first_label = internal_label(&lowered);
        internal_instruction(&lowered, ENCODER_LABEL, first_label, 0);
    }
    const Function *main_function = find_function(program, "main");
    lowered.arguments = (cpu == TARGET_CPU_ARM64 || cpu == TARGET_CPU_RISCV64) && main_function->parameters.count != 0;
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(cpu)) {
        lowered.arguments = main_function->parameters.count != 0;
        lowered.linux32_entry_sp = lowered.arguments || find_function(program, "environment_value") != NULL ||
                                   find_function(program, "environment_entries") != NULL;
        if (lowered.linux32_entry_sp) {
            lowered.arm64_zero_fill = 4;
        }
    }
#endif
    int main_label = internal_function_label(&lowered, main_function);
    internal_console_entry(&lowered, main_label, -1, -1);
    if (!internal_lower_functions(&lowered, true)) {
        free(lowered.instructions.data);
        free(lowered.data.data);
        free(lowered.writable.data);
        free(lowered.globals.items);
        free(lowered.strings.items);
        free(lowered.arm64_asm_labels.items);
        free(lowered.arm64_asm_references.items);
        free(lowered.arm64_pointer_fixups.data);
        return (TextBuffer){0};
    }
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(cpu)) {
        internal_linux32_runtime(&lowered);
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (cpu == TARGET_CPU_RISCV64) {
        internal_riscv64_runtime(&lowered);
        internal_riscv64_link_asm(&lowered, units, NULL, NULL);
    }
#endif
    if (cpu != TARGET_CPU_ARM64 && lowered.writes) {
        if (lowered.windows) {
            internal_stdout_windows(&lowered);
        } else {
            internal_stdout(&lowered);
        }
    }
#ifdef RAZUM_ARM64_ENCODER
    if (cpu == TARGET_CPU_ARM64) {
        internal_arm64_runtime(&lowered);
        internal_arm64_link_asm(&lowered, units, NULL, NULL);
    }
#endif
#if !defined(RAZUM_ARM64_ENCODER) && !defined(RAZUM_RISCV64_ENCODER)
    (void)units;
#endif
    TextBuffer image = internal_image(&lowered, listing, first_label);
    free(lowered.instructions.data);
    free(lowered.data.data);
    free(lowered.writable.data);
    free(lowered.globals.items);
    free(lowered.strings.items);
    free(lowered.arm64_asm_labels.items);
    free(lowered.arm64_asm_references.items);
    free(lowered.arm64_pointer_fixups.data);
    if (image.data == NULL) {
        fatal_error("the internal encoder could not lay out the executable");
    }
    return image;
}
#endif
