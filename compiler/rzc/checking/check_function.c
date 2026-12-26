#include "checking/checking.h"

#include "analysis/analysis.h"
#include "common/diagnostics.h"

void check_function(Checker *checker, Function *function) {
    if (function->extern_dll != NULL) {
        return;
    }
    function->body_checked = true;
    diagnostic_source_path = function->source_path;
    checker->function = function;
    checker->loop_depth = 0;
    checker->switch_depth = 0;
    checker->hoist_target = NULL;
    checker->temp_counter = 0;
    checker->scopes = (Scopes){0};
    checker->scopes.function = function;
    checker->scopes.program = checker->program;
    int position = 0;
    for (int index = 0; index < function->parameters.count; index++) {
        Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        parameter->symbol = scopes_declare(&checker->scopes, parameter->name, parameter->shape, SYMBOL_PARAMETER,
                                           parameter->line, parameter->column, position);
        parameter->symbol->parameter_number = index;
        position += parameter->symbol->length_label != NULL ? 2 : 1;
    }
    function->return_position = position;
    if (function->result == RESULT_MAIN && !always_returns(function->body)) {
        Statement *fallback = new_statement(STATEMENT_RETURN, function->end_line, 1);
        arena_list_push(&function->body->block, fallback);
    }
    lower_multi_return(function);
    lower_defer(function);
    check_block_statements(checker, function->body);
    prune_unused_locals(function);
    if (function->return_type == TYPE_UNKNOWN && function->result == RESULT_INFERRED_BODY) {
        function->return_type = TYPE_VOID;
        function->return_shape->kind = TYPE_VOID;
    }
    if (function->return_type != TYPE_VOID && !always_returns(function->body) &&
        (function->result == RESULT_INFERRED_BODY || owned_record(function->return_shape) || !ends_with_asm(function->body))) {
        compile_error(function->line, function->column, "'%s' can reach its end without returning %s",
                      function->name, type_with_article(function->return_type));
    }
}
