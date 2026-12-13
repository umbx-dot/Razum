#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <ctype.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

int arm64_asm_label(InternalProgram *program, const char *name, const char *scope, const char *path, int line, bool define) {
    size_t length = strlen(name);
    if (length == 0 || isdigit((unsigned char)name[0])) {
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
            if (define && label->defined) {
                diagnostic_source_path = path;
                compile_error(line, 1, "duplicate AArch64 assembly label '%s'", name);
            }
            label->defined |= define;
            return label->number;
        }
    }
    Arm64AsmLabel *label = arena_alloc(sizeof *label);
    *label = (Arm64AsmLabel){arena_copy_text(name, length), scope, path, line, internal_label(program), define};
    list_push(&program->arm64_asm_labels, label);
    return label->number;
}
#endif
