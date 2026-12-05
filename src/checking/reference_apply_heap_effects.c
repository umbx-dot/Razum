#include "checking/reference_lifetime.h"

ReferenceState reference_apply_heap_effects(ReferenceCheck *check, ReferenceState before, ReferenceState after, const Expression *call) {
    const Function *target = call->call.target;
    const ReferenceSummary *summary = target->reference_summary;
    if (check->infer_heap_effects || (check->report && before.checks_free)) {
        for (const ReferenceParameter *parameter = summary->accesses; parameter != NULL; parameter = parameter->next) {
            ReferenceOrigin origin = reference_argument(check, before, call, parameter);
            const Expression *argument = LIST_AT(call->call.arguments, Expression, parameter->index);
            reference_check_released_access(check, before, origin, argument);
            if (check->infer_heap_effects) {
                check->summary->accesses = reference_parameters_union(check->summary->accesses, origin.parameters);
            }
        }
    }
    for (const ReferenceParameter *parameter = summary->releases; parameter != NULL; parameter = parameter->next) {
        const Expression *argument = LIST_AT(call->call.arguments, Expression, parameter->index);
        ReferenceOrigin origin = reference_argument(check, before, call, parameter);
        after = reference_check_free(check, before, after, origin, argument, target);
    }
    return after;
}
