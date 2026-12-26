#include "checking/checking.h"

#include "common/diagnostics.h"

static void check_inferred_body(void *data) {
    Checker *checker = data;
    check_function(checker, checker->function);
}

void infer_function_result(Program *program, Function *function, int line, int column) {
    if (function->result == RESULT_INFERRED_BODY) {
        if (function->return_type != TYPE_UNKNOWN) {
            return;
        }
        compile_error(line, column, "recursive return inference for '%s' needs an explicit return type", function->name);
    }
    if (function->result != RESULT_PENDING) {
        return;
    }
    if (!program->signatures_ready) {
        compile_error(line, column, "type definitions and constant sizes cannot use inferred function '%s'", function->name);
    }
    const char *path = diagnostic_source_path;
    Checker checker = {.program = program, .function = function};
    function->result = RESULT_INFERRED_BODY;
    diagnostic_try(check_inferred_body, &checker);
    function->result = RESULT_RESOLVED;
    diagnostic_source_path = path;
}
