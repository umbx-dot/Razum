#include "checking/checking.h"
#include "checking/reference_lifetime.h"

ReferenceState reference_store_indirect(ReferenceCheck *check, ReferenceState state, const Expression *target,
                                        const Expression *value) {
    const Expression *base;
    int offset = 0;
    switch (target->kind) {
        case EXPRESSION_DEREF:
            base = target->unary.operand;
            break;
        case EXPRESSION_FIELD:
            base = target->field.base;
            offset = target->field.field->offset;
            break;
        case EXPRESSION_INDEX: {
            base = target->index.base;
            const Expression *index = target->index.index;
            const Expression *folded = index->kind == EXPRESSION_INT ? index : try_fold_integer(index);
            int width = shape_size(target->shape);
            offset = folded != NULL && folded->kind == EXPRESSION_INT && !folded->int_literal.too_large &&
                     width > 0 && (uint64_t)folded->int_literal.value <= (uint64_t)INT32_MAX / (unsigned)width
                     ? (int)folded->int_literal.value * width : -1;
            break;
        }
        default:
            return state;
    }
    if (base->type != TYPE_POINTER) {
        return state;
    }
    ReferencePlace place = reference_output_place(check, state, base);
    const ReferenceParameter *parameters = NULL;
    if (place.symbol == NULL) {
        parameters = reference_value(check, state, base).parameters;
    }
    ReferenceState result = state;
    for (const ReferenceFact *fact = reference_contents(check, state, target->shape, value); fact != NULL; fact = fact->next) {
        int position = reference_place_offset((ReferencePlace){.offset = offset}, fact->offset).offset;
        result = reference_write(check, result, place, parameters, position, fact->origin, value, false);
    }
    return result;
}
