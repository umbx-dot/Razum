#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
int internal_linux32_slot(const Function *function, const Symbol *symbol) {
    int bytes = 0;
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *item = LIST_AT(function->locals, Symbol, index);
        int words = 1;
        if (item->type == TYPE_ARRAY && item->shape->element->kind == TYPE_INT && item->shape->count > 0) {
            words = item->shape->count;
        } else if (item->type != TYPE_INT) {
            return -1;
        }
        if (item->is_reference || words > (1008 - bytes) / 4) {
            return -1;
        }
        if (item == symbol) {
            return bytes;
        }
        bytes += 4 * words;
    }
    return symbol == NULL ? (bytes + 15) & ~15 : -1;
}
#endif
