#include "checking/reference_lifetime.h"

bool reference_infer_factory(const Function *function) {
    ReferenceCheck check = {
        .function = function,
        .infer_aliases = true,
        .reference_result = true,
        .check_calls = true,
        .inspect_factory = true,
    };
    ReferenceFlow result = analyze_reference_statement(&check, reference_entry(function, true), function->body);
    return check.saw_allocation_return && !check.other_return && !result.normal.reachable;
}
