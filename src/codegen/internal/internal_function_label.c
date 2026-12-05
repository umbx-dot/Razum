#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "common/arena.h"

int internal_function_label(InternalProgram *program, const Function *function) {
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *pending = LIST_AT(program->functions, InternalFunction, index);
        if (pending->function == function) {
            return pending->label;
        }
    }
    InternalFunction *pending = arena_alloc(sizeof *pending);
    pending->function = function;
    pending->label = internal_label(program);
    list_push(&program->functions, pending);
    return pending->label;
}
#endif
