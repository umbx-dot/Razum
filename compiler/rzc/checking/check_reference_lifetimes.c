#include "checking/checking.h"
#include "checking/reference_lifetime.h"

#include <stdlib.h>

#include "analysis/analysis.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static void queue_summary(PointerList *queue, ReferenceSummary *summary) {
    if (!summary->queued) {
        list_push(queue, summary);
        summary->queued = true;
    }
}

static bool needs_summary(const Function *function) {
    if (tracks_reference(function->return_type)) {
        return true;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Symbol *parameter = LIST_AT(function->parameters, Parameter, index)->symbol;
        if (tracks_reference(parameter->type) || parameter->is_reference) {
            return true;
        }
    }
    return false;
}

static void infer_factory_results(const Program *program, PointerList *queue) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (function->uses_new && function->return_type == TYPE_POINTER && function->reference_summary != NULL) {
            queue_summary(queue, function->reference_summary);
        }
    }
    while (queue->count != 0) {
        ReferenceSummary *summary = LIST_AT(*queue, ReferenceSummary, --queue->count);
        summary->queued = false;
        if (summary->returns_allocation || !reference_infer_factory(summary->function)) {
            continue;
        }
        summary->returns_allocation = true;
        for (int index = 0; index < summary->callers.count; index++) {
            ReferenceSummary *caller = LIST_AT(summary->callers, ReferenceSummary, index);
            if (caller->function->return_type == TYPE_POINTER) {
                queue_summary(queue, caller);
            }
        }
    }
}

void check_reference_lifetimes(const Program *program) {
    PointerList queue = {0};
    bool has_free = false;
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (!function->body_checked) {
            continue;
        }
        has_free |= function->uses_free;
        if (function->body != NULL && function->extern_dll == NULL &&
            needs_summary(function) && !contains_asm(function->body)) {
            ReferenceSummary *summary = arena_alloc(sizeof *summary);
            summary->function = function;
            function->reference_summary = summary;
            queue_summary(&queue, summary);
        }
    }
    bool has_retention = false;
    bool has_releases = false;
    while (queue.count != 0) {
        ReferenceSummary *summary = LIST_AT(queue, ReferenceSummary, --queue.count);
        summary->queued = false;
        const ReferenceParameter *previous = summary->returns;
        const ReferenceParameter *previous_interiors = summary->interior_returns;
        const ReferenceParameter *previous_retains = summary->retains;
        const ReferenceWrite *previous_writes = summary->writes;
        const ReferenceParameter *previous_releases = summary->releases;
        const ReferenceParameter *previous_accesses = summary->accesses;
        const ReferenceParameter *previous_replacements = summary->replaces;
        analyze_reference_lifetimes(summary->function, summary, false, true, has_free);
        has_retention |= summary->retains != NULL || summary->writes != NULL;
        has_releases |= summary->releases != NULL;
        if (summary->returns != previous || summary->interior_returns != previous_interiors ||
            summary->retains != previous_retains || summary->writes != previous_writes ||
            summary->releases != previous_releases || summary->accesses != previous_accesses ||
            summary->replaces != previous_replacements) {
            for (int index = 0; index < summary->callers.count; index++) {
                queue_summary(&queue, LIST_AT(summary->callers, ReferenceSummary, index));
            }
        }
    }
    if (has_free) {
        infer_factory_results(program, &queue);
    }
    free(queue.items);
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (function->body != NULL && function->body_checked && function->extern_dll == NULL) {
            diagnostic_source_path = function->source_path;
            bool call_releases = has_releases && (function->reference_summary == NULL ||
                                                  function->reference_summary->calls_release);
            analyze_reference_lifetimes(function, NULL, true, has_retention, call_releases);
        }
        if (function->reference_summary != NULL) {
            free(function->reference_summary->callers.items);
            function->reference_summary->callers = (PointerList){0};
        }
    }
}
