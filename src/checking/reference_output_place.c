#include "checking/reference_lifetime.h"

ReferencePlace reference_output_place(ReferenceCheck *check, ReferenceState state, const Expression *pointer) {
    if (pointer->kind == EXPRESSION_ADDRESS) {
        ReferencePlace place = reference_place(pointer->unary.operand);
        if (place.symbol != NULL) {
            return place;
        }
    }
    if (is_aggregate(pointer->type)) {
        return reference_place(pointer);
    }
    return reference_value(check, state, pointer).target;
}
