#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

typedef struct {
    const Symbol *root;
    const Symbol *destination;
    const Expression *value;
} ReferenceEscape;

static void report_escape(void *data) {
    const ReferenceEscape *escape = data;
    if (escape->destination == NULL) {
        compile_error(escape->value->line, escape->value->column, "cannot return a reference to local storage '%s'",
                      escape->root->name);
    }
    if (escape->destination->kind == SYMBOL_PARAMETER && !escape->destination->is_reference) {
        compile_error(escape->value->line, escape->value->column,
                      "cannot store a reference to local storage '%s' through output parameter '%s'",
                      escape->root->name, escape->destination->name);
    }
    compile_error(escape->value->line, escape->value->column,
                  "cannot store a reference to local storage '%s' in '%s', which outlives it",
                  escape->root->name, escape->destination->name);
}

bool check_reference_escape(const Symbol *destination, const Expression *value, const Symbol *root) {
    if (root == NULL || (destination != NULL && destination->kind != SYMBOL_GLOBAL &&
        !destination->is_reference && destination->scope_depth >= root->scope_depth)) {
        return true;
    }
    ReferenceEscape escape = {.root = root, .destination = destination, .value = value};
    return diagnostic_try(report_escape, &escape);
}

void check_reference_output_escape(const Symbol *destination, const Expression *value, const Symbol *root) {
    if (root != NULL) {
        ReferenceEscape escape = {.root = root, .destination = destination, .value = value};
        diagnostic_try(report_escape, &escape);
    }
}
