#include "checking/reference_lifetime.h"

ReferenceOrigin reference_call_result(ReferenceCheck *check, ReferenceState state, const Expression *call) {
    const Function *target = call->call.target;
    ReferenceOrigin result = {0};
    if (!tracks_reference(call->type) || target == NULL || target->reference_summary == NULL) {
        return result;
    }
    ReferenceSummary *summary = target->reference_summary;
    reference_watch_summary(check->summary, summary);
    if (summary->returns_allocation && (state.checks_free || check->infer_heap_effects)) {
        return (ReferenceOrigin){.allocation = call, .fresh = true};
    }
    bool found = false;
    for (const ReferenceParameter *parameter = summary->returns; parameter != NULL; parameter = parameter->next) {
        ReferenceOrigin argument = reference_argument(check, state, call, parameter);
        result = found ? reference_union(result, argument) : argument;
        found = true;
    }
    for (const ReferenceParameter *parameter = summary->interior_returns; parameter != NULL; parameter = parameter->next) {
        ReferenceOrigin argument = reference_argument(check, state, call, parameter);
        argument.interior = true;
        result = found ? reference_union(result, argument) : argument;
        found = true;
    }
    return result;
}
