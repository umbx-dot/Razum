#include "codegen/codegen.h"

void emit_array_parameter_bounds(FunctionContext *context, TextBuffer *output) {
    const Function *function = context->function;
    if (!function->is_exported && !function->address_taken) {
        return;
    }
    for (int index = 0; index < function->parameters.count; index++) {
        const Symbol *symbol = LIST_AT(function->parameters, Parameter, index)->symbol;
        if (symbol->length_label != NULL) {
            text_line(output, "    cmp qword [rsp + %s], 2147483647", symbol->length_label);
            text_line(output, "    ja .@bounds_failure");
            context->has_bounds_trap = true;
        }
    }
}
