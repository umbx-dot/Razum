#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "checking/checking.h"
#include "common/arena.h"

int internal_function_label(InternalProgram *program, const Function *function) {
    if (program->runtime_libraries != NULL) {
        const char *name = linux_text_replacement(function);
        const Function *replacement = name == NULL ? NULL : find_function(program->runtime_libraries, name);
        if (replacement != NULL) {
            function = replacement;
        }
    }
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *pending = LIST_AT(program->functions, InternalFunction, index);
        if (pending->function == function) {
            return pending->label;
        }
    }
    InternalFunction *pending = arena_alloc(sizeof *pending);
    pending->function = function;
    pending->label = internal_label(program);
    arena_list_push(&program->functions, pending);
    return pending->label;
}
#endif
