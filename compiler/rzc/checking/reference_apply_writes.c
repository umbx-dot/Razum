#include "checking/reference_lifetime.h"

ReferenceState reference_apply_writes(ReferenceCheck *check, ReferenceState state, const Expression *call) {
    ReferenceState result = state;
    const ReferenceSummary *summary = call->call.target->reference_summary;
    const ReferenceParameter *replaces = check->infer_heap_effects || state.checks_free ? summary->replaces : NULL;
    for (const ReferenceParameter *slot = replaces; slot != NULL; slot = slot->next) {
        const Expression *argument = LIST_AT(call->call.arguments, Expression, slot->index);
        ReferencePlace place = reference_place_offset(reference_output_place(check, state, argument), slot->offset);
        result = reference_replace_output(check, result, place);
    }
    for (const ReferenceWrite *write = summary->writes; write != NULL; write = write->next) {
        const Expression *argument = LIST_AT(call->call.arguments, Expression, write->parameter);
        const Expression *value = LIST_AT(call->call.arguments, Expression, write->source->index);
        ReferenceOrigin source = reference_argument(check, state, call, write->source);
        source.interior |= write->interior;
        ReferencePlace place = reference_output_place(check, state, argument);
        const ReferenceParameter *parameters = NULL;
        if (place.symbol == NULL) {
            parameters = reference_value(check, state, argument).parameters;
        }
        int offset = write->offset;
        if (place.symbol != NULL && place.symbol->is_reference && place.offset != 0 &&
            place.symbol->shape->kind == TYPE_ARRAY && place.symbol->shape->count < 0) {
            offset = -1;
        }
        result = reference_write(check, result, place, parameters, offset, source, value, true);
    }
    return result;
}
