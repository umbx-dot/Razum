#include "checking/reference_lifetime.h"

ReferenceOrigin reference_argument(ReferenceCheck *check, ReferenceState state, const Expression *call,
                                   const ReferenceParameter *parameter) {
    const Expression *argument = LIST_AT(call->call.arguments, Expression, parameter->index);
    if (parameter->kind == REFERENCE_PARAMETER_STORAGE && is_aggregate(argument->type)) {
        return reference_storage(check, state, argument);
    }
    if (parameter->kind == REFERENCE_PARAMETER_CONTENTS) {
        ReferencePlace place = reference_place_offset(reference_output_place(check, state, argument), parameter->offset);
        return reference_read_place(check, state, place, 1);
    }
    return reference_value(check, state, argument);
}
