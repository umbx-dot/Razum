#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

#include "common/diagnostics.h"
#include "linking/linking.h"

void internal_riscv64_link_asm(InternalProgram *program, const PointerList *units, TextBuffer *symbols, TextBuffer *names) {
    program->function = NULL;
    for (int index = 0; index < program->arm64_asm_references.count; index++) {
        const Arm64AsmLabel *label = LIST_AT(program->arm64_asm_references, Arm64AsmLabel, index);
        if (label->defined) {
            continue;
        }
        const AsmUnit *definition = NULL;
        if (label->scope == NULL && units != NULL) {
            for (int unit = 0; unit < units->count; unit++) {
                const AsmUnit *candidate = LIST_AT(*units, AsmUnit, unit);
                if (strncmp(candidate->origin, "<rzc>/", 6) != 0 && unit_defines(candidate, label->name)) {
                    if (definition != NULL) {
                        diagnostic_source_path = label->path;
                        compile_error(label->line, 1, "'%s' is defined in both %s and %s", label->name, definition->origin, candidate->origin);
                    }
                    definition = candidate;
                }
            }
        }
        if (definition != NULL) {
            internal_riscv64_asm(program, definition->text, definition->origin, 1);
        }
    }
    for (int index = 0; index < program->arm64_asm_references.count; index++) {
        const Arm64AsmLabel *label = LIST_AT(program->arm64_asm_references, Arm64AsmLabel, index);
        if (label->defined) {
            continue;
        }
        diagnostic_source_path = label->path;
        if (!label->external) {
            compile_error(label->line, 1, "undefined RISC-V64 assembly label '%s'", label->name);
        }
        if (!program->arm64_relocatable || symbols == NULL || names == NULL) {
            compile_error(label->line, 1, "RISC-V64 external symbol '%s' requires --object and a native linker", label->name);
        }
        compile_error(label->line, 1, "RISC-V64 external symbol '%s' requires --object and a native linker", label->name);
    }
}
#endif
