#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

static void report_released_access(void *data) {
    const Expression *pointer = data;
    compile_error(pointer->line, pointer->column, "cannot access a heap allocation after it was freed");
}

void reference_check_released_access(ReferenceCheck *check, ReferenceState state, ReferenceOrigin origin, const Expression *pointer) {
    if (check->report && state.checks_free &&
        (origin.released || reference_parameters_overlap(state.released_parameters, origin.parameters))) {
        diagnostic_try(report_released_access, (void *)pointer);
    }
}

void reference_check_heap_access(ReferenceCheck *check, ReferenceState state, const Expression *pointer) {
    if (!check->infer_heap_effects && (!check->report || !state.checks_free)) {
        return;
    }
    ReferenceOrigin origin;
    if (pointer->type == TYPE_POINTER || pointer->type == TYPE_STRING) {
        origin = reference_value(check, state, pointer);
    } else if (pointer->kind == EXPRESSION_NAME && pointer->name.symbol->is_reference && is_aggregate(pointer->type)) {
        origin = reference_storage(check, state, pointer);
    } else {
        return;
    }
    reference_check_released_access(check, state, origin, pointer);
    if (check->infer_heap_effects) {
        check->summary->accesses = reference_parameters_union(check->summary->accesses, origin.parameters);
    }
}
