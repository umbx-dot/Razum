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
    checker->closure_bindings = NULL;
    checker->defer_stack = (PointerList){0};
    checker->defer_break_base = 0;
    checker->defer_continue_base = 0;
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
    for (int index = 0; index < function->requires_clauses.count; index++) {
        check_condition(checker, LIST_AT(function->requires_clauses, Expression, index), "a requires contract");
    }
    lower_multi_return(function);
    check_block_statements(checker, function->body);
    prune_unused_locals(function);
    if (function->return_type == TYPE_UNKNOWN && function->result == RESULT_INFERRED_BODY) {
        function->return_type = TYPE_VOID;
        function->return_shape->kind = TYPE_VOID;
    }
    if (function->ensures_clauses.count > 0) {
        int saved_locals = function->locals.count;
        int saved_declared = function->declared.count;
        scopes_push(&checker->scopes);
        if (function->return_type != TYPE_VOID) {
            scopes_declare(&checker->scopes, "result", function->return_shape, SYMBOL_LOCAL,
                           function->line, function->column, 0);
        }
        for (int index = 0; index < function->ensures_clauses.count; index++) {
            check_condition(checker, LIST_AT(function->ensures_clauses, Expression, index), "an ensures contract");
        }
        scopes_pop(&checker->scopes);
        function->locals.count = saved_locals;
        function->declared.count = saved_declared;
    }
    if ((function->return_type != TYPE_VOID || function->sret_shape != NULL) && !always_returns(function->body) &&
        (function->result == RESULT_INFERRED_BODY || owned_record(function->return_shape) || function->sret_shape != NULL || !ends_with_asm(function->body))) {
        compile_error(function->line, function->column, "'%s' can reach its end without returning %s",
                      function->name, function->sret_shape != NULL ? describe_shape(function->sret_shape) : type_with_article(function->return_type));
    }
}
