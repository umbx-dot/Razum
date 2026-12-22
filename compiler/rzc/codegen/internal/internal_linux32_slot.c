#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_type(const Shape *shape) {
    if (shape == NULL) {
        return false;
    }
    return shape->kind == TYPE_INT || shape->kind == TYPE_BOOL ||
           ((shape->kind == TYPE_ARRAY || shape->kind == TYPE_POINTER) && shape->element->kind == TYPE_INT);
}

int internal_linux32_slot(const Function *function, const Symbol *symbol) {
    int bytes = 0;
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *item = LIST_AT(function->locals, Symbol, index);
        if (!internal_linux32_type(item->shape) || (item->is_reference && item->type != TYPE_ARRAY)) {
            return -1;
        }
        int words = 1;
        if (item->type == TYPE_ARRAY) {
            words = item->length_label != NULL ? 2 : item->shape->count;
        }
        if (words <= 0 || words > (1008 - bytes) / 4) {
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
