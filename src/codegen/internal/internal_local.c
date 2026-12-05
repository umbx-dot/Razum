#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
int internal_local(const InternalProgram *program, const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_LOCAL || symbol->type != TYPE_INT) {
        return -1;
    }
    for (int index = 0; index < program->function->locals.count; index++) {
        if (program->function->locals.items[index] == symbol) {
            return index * 4 + program->spills * 8;
        }
    }
    return -1;
}
#endif
