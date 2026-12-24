#include "checking/checking.h"
#include "checking/reference_lifetime.h"

ReferenceOrigin reference_storage(ReferenceCheck *check, ReferenceState state, const Expression *place) {
    switch (place->kind) {
        case EXPRESSION_NAME: {
            const Symbol *symbol = place->name.symbol;
            ReferenceOrigin origin = {0};
            if (symbol->is_reference && !owns_storage(symbol->shape)) {
                if (check->summary != NULL || state.checks_free) {
                    origin = reference_parameter(symbol, REFERENCE_PARAMETER_STORAGE, 0);
                }
            } else {
                origin.local = symbol->kind == SYMBOL_GLOBAL ? NULL : symbol;
                origin.nonheap = state.checks_free;
            }
            origin.target = (ReferencePlace){.symbol = symbol};
            return origin;
        }
        case EXPRESSION_FIELD:
        case EXPRESSION_INDEX: {
            const Expression *base = place->kind == EXPRESSION_FIELD ? place->field.base : place->index.base;
            ReferenceOrigin origin;
            if (base->type == TYPE_POINTER || base->type == TYPE_STRING) {
                origin = reference_value(check, state, base);
                if (origin.allocation != NULL || origin.parameters != NULL) {
                    if (place->kind == EXPRESSION_FIELD) {
                        origin.interior |= place->field.field->offset != 0;
                        origin.fresh &= place->field.field->offset == 0;
                    } else {
                        const Expression *index = place->index.index;
                        const Expression *offset = index->kind == EXPRESSION_INT ? index : try_fold_integer(index);
                        origin.interior |= offset != NULL && offset->kind == EXPRESSION_INT &&
                                           !offset->int_literal.too_large && offset->int_literal.value != 0;
                        origin.fresh &= offset != NULL && offset->kind == EXPRESSION_INT &&
                                        !offset->int_literal.too_large && offset->int_literal.value == 0;
                    }
                }
                origin.target = (ReferencePlace){0};
            } else {
                origin = reference_storage(check, state, base);
                origin.target = reference_place(place);
                origin.interior |= origin.parameters != NULL && origin.target.offset > 0;
            }
            return origin;
        }
        case EXPRESSION_DEREF:
            return reference_value(check, state, place->unary.operand);
        default:
            break;
    }
    return (ReferenceOrigin){0};
}
