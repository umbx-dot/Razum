#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

typedef struct {
    const Function *target;
    const Expression *argument;
    const Symbol *root;
} RetainedReference;

static void report_retained(void *data) {
    const RetainedReference *retained = data;
    compile_error(retained->argument->line, retained->argument->column,
                  "cannot pass a reference to local storage '%s' to '%s', which can store it globally",
                  retained->root->name, retained->target->name);
}

ReferenceState reference_check_call(ReferenceCheck *check, ReferenceState state, const Expression *call) {
    if (call->call.is_free) {
        const Expression *argument = LIST_AT(call->call.arguments, Expression, 0);
        return reference_check_free(check, state, state, reference_value(check, state, argument), argument, NULL);
    }
    const Function *target = call->call.target;
    if (target == NULL || target->reference_summary == NULL) {
        return state;
    }
    ReferenceSummary *summary = target->reference_summary;
    reference_watch_summary(check->summary, summary);
    if (check->infer_heap_effects && summary->releases != NULL) {
        check->summary->calls_release = true;
    }
    ReferenceOrigin retained = {.parameters = check->summary == NULL ? NULL : check->summary->retains};
    for (const ReferenceParameter *parameter = summary->retains; parameter != NULL; parameter = parameter->next) {
        ReferenceOrigin argument = reference_argument(check, state, call, parameter);
        if (check->report && argument.local != NULL) {
            RetainedReference escape = {.target = target, .root = argument.local,
                                        .argument = LIST_AT(call->call.arguments, Expression, parameter->index)};
            diagnostic_try(report_retained, &escape);
        }
        retained = reference_union(retained, (ReferenceOrigin){.parameters = argument.parameters});
    }
    if (check->summary != NULL) {
        check->summary->retains = retained.parameters;
    }
    return reference_apply_heap_effects(check, state, reference_apply_writes(check, state, call), call);
}
