#include "analysis/analysis.h"
#include "checking/reference_lifetime.h"

void analyze_reference_lifetimes(const Function *function, ReferenceSummary *summary, bool report, bool check_calls, bool heap_effects) {
    ReferenceCheck check = {
        .function = function,
        .summary = summary,
        .infer_aliases = summary != NULL || !contains_asm(function->body),
        .report = report,
        .reference_result = tracks_reference(function->return_type),
        .check_calls = check_calls || function->uses_free || heap_effects,
        .infer_heap_effects = summary != NULL && heap_effects,
    };
    ReferenceState state = reference_entry(function, report && (function->uses_free || heap_effects));
    analyze_reference_statement(&check, state, function->body);
}
