#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

typedef struct {
    const Expression *argument;
    const Function *target;
    const char *reason;
} InvalidRelease;

static void report_invalid_release(void *data) {
    const InvalidRelease *release = data;
    if (release->target != NULL) {
        compile_error(release->argument->line, release->argument->column, "'%s' can free %s",
                      release->target->name, release->reason);
    }
    compile_error(release->argument->line, release->argument->column, "cannot free %s", release->reason);
}

ReferenceState reference_check_free(ReferenceCheck *check, ReferenceState before, ReferenceState after, ReferenceOrigin origin,
                                    const Expression *argument, const Function *target) {
    const char *reason = NULL;
    if (origin.nonheap) {
        reason = "a pointer to non-heap storage";
    } else if (origin.released || reference_parameters_overlap(before.released_parameters, origin.parameters)) {
        reason = "a pointer whose allocation was already freed";
    } else if (origin.interior && origin.allocation != NULL) {
        reason = "an interior pointer to a heap allocation";
    }
    if (check->report && reason != NULL) {
        InvalidRelease release = {argument, target, reason};
        diagnostic_try(report_invalid_release, &release);
    }
    if (origin.nonheap || origin.interior) {
        return after;
    }
    if (check->infer_heap_effects) {
        check->summary->releases = reference_parameters_union(check->summary->releases, origin.parameters);
    }
    if (before.checks_free) {
        after.released_parameters = reference_parameters_release(after.released_parameters, origin.parameters);
        after = reference_update_allocation(after, origin, false);
    }
    return after;
}
