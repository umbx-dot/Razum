#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "common/diagnostics.h"
#include "linking/linking.h"

void internal_arm64_link_asm(InternalProgram *program, const PointerList *units) {
    program->function = NULL;
    for (int index = 0; index < program->arm64_asm_labels.count; index++) {
        const Arm64AsmLabel *label = LIST_AT(program->arm64_asm_labels, Arm64AsmLabel, index);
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
            internal_arm64_asm(program, definition->text, definition->origin, 1);
        }
        if (!label->defined) {
            diagnostic_source_path = label->path;
            compile_error(label->line, 1, "undefined AArch64 assembly label '%s'", label->name);
        }
    }
}
#endif
