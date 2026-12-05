#include "checking/reference_lifetime.h"

void expose_reference_place(const Expression *place) {
    while (place->kind == EXPRESSION_FIELD || place->kind == EXPRESSION_INDEX) {
        place = place->kind == EXPRESSION_FIELD ? place->field.base : place->index.base;
        if (!is_aggregate(place->type)) {
            return;
        }
    }
    if (place->kind == EXPRESSION_NAME && place->name.symbol->kind != SYMBOL_GLOBAL) {
        place->name.symbol->reference_exposed = true;
    }
}
