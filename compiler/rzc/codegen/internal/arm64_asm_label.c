#include "codegen/internal/arm64_assembly.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
#include <ctype.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

int arm64_asm_label(InternalProgram *program, const char *name, const char *scope, const char *path, int line, Arm64AsmLabelUse use) {
    size_t length = strlen(name);
    if (length == 0 || isdigit((unsigned char)name[0]) || (*name == '.' && use == ARM64_ASM_EXTERNAL)) {
        return -1;
    }
    for (size_t index = 0; index < length; index++) {
        if (!isalnum((unsigned char)name[index]) && strchr("_.$@", name[index]) == NULL) {
            return -1;
        }
    }
    if (*name != '.') {
        scope = NULL;
    }
    for (int index = 0; index < program->arm64_asm_labels.count; index++) {
        Arm64AsmLabel *label = LIST_AT(program->arm64_asm_labels, Arm64AsmLabel, index);
        if (label->scope == scope && strcmp(label->name, name) == 0) {
            if (use == ARM64_ASM_DEFINITION && label->defined) {
                diagnostic_source_path = path;
                compile_error(line, 1, "duplicate %s assembly label '%s'",
                              program->cpu == TARGET_CPU_RISCV64 ? "RISC-V64" : "AArch64", name);
            }
            label->defined |= use == ARM64_ASM_DEFINITION;
            if (use == ARM64_ASM_REFERENCE && !label->referenced) {
                label->path = path;
                label->line = line;
                list_push(&program->arm64_asm_references, label);
            }
            label->referenced |= use == ARM64_ASM_REFERENCE;
            label->external |= use == ARM64_ASM_EXTERNAL;
            return label->number;
        }
    }
    Arm64AsmLabel *label = arena_alloc(sizeof *label);
    *label = (Arm64AsmLabel){.name = arena_copy_text(name, length), .scope = scope, .path = path, .line = line,
                             .number = internal_label(program), .defined = use == ARM64_ASM_DEFINITION,
                             .referenced = use == ARM64_ASM_REFERENCE, .external = use == ARM64_ASM_EXTERNAL};
    list_push(&program->arm64_asm_labels, label);
    if (label->referenced) {
        list_push(&program->arm64_asm_references, label);
    }
    return label->number;
}
#endif
