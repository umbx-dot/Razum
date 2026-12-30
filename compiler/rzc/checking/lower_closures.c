#include "checking/lower_closures_internal.h"
#include "checking/declaration_names.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static int anon_fn_counter = 0;

static void check_anon_body(void *data) {
    Checker *checker = data;
    check_function(checker, checker->function);
}

static void add_capture_param(Checker *checker, Function *fn, ClosureCapture *info, int id, int idx,
                              PointerList *mutated_names, PointerList *cap_exprs, bool snapshot) {
    int line = fn->line, col = fn->column;
    Symbol *sym = info->symbol;
    bool ptr_cap = info->mutated && !is_aggregate(sym->type);
    Shape *pshape = clone_shape(sym->shape);
    if (managed_array(pshape) && pshape->element != NULL && pshape->element->kind == TYPE_CHAR) {
        pshape = new_shape(TYPE_STRING, line, col);
    } else {
        pshape->pointer_mode = POINTER_RAW;
    }
    if (ptr_cap) {
        Shape *ptr = new_shape(TYPE_POINTER, line, col);
        ptr->element = pshape;
        pshape = ptr;
        arena_list_push(mutated_names, (void *)info->name);
    }
    Parameter *cp = arena_alloc(sizeof *cp);
    cp->name = info->name;
    cp->shape = pshape;
    cp->type = pshape->kind;
    cp->line = line;
    cp->column = col;
    arena_list_push(&fn->parameters, cp);
    if (cap_exprs == NULL) {
        return;
    }
    Expression *src = new_expression(EXPRESSION_NAME, line, col);
    src->name.name = info->name;
    if (ptr_cap) {
        sym->address_taken = true;
        Expression *addr = new_expression(EXPRESSION_ADDRESS, line, col);
        addr->unary.operand = src;
        arena_list_push(cap_exprs, addr);
    } else if (snapshot && !is_aggregate(sym->type) && checker->hoist_target != NULL) {
        char sbuf[48];
        snprintf(sbuf, sizeof sbuf, "@cap_%d_%d", id, idx);
        const char *sname = arena_copy_text(sbuf, strlen(sbuf));
        Statement *sdecl = new_statement(STATEMENT_DECLARATION, line, col);
        sdecl->declaration.name = sname;
        sdecl->declaration.shape = clone_shape(pshape);
        sdecl->declaration.type = pshape->kind;
        sdecl->declaration.initial = src;
        check_statement(checker, sdecl);
        arena_list_push(checker->hoist_target, sdecl);
        Expression *snap = new_expression(EXPRESSION_NAME, line, col);
        snap->name.name = sname;
        arena_list_push(cap_exprs, snap);
    } else {
        arena_list_push(cap_exprs, src);
    }
}

static Function *hoist_closure(Checker *checker, Expression *literal, PointerList *captures,
                               PointerList *cap_exprs, bool snapshot_values) {
    Program *program = checker->program;
    int line = literal->line, col = literal->column, id = ++anon_fn_counter;
    char name_buf[48];
    snprintf(name_buf, sizeof name_buf, "__anon_fn_%d", id);
    Function *fn = arena_alloc(sizeof *fn);
    fn->name = arena_copy_text(name_buf, strlen(name_buf));
    fn->line = line;
    fn->column = col;
    fn->source_path = checker->function != NULL ? checker->function->source_path : program->main_path;
    fn->source_text = checker->function != NULL ? checker->function->source_text : NULL;
    Function *lit = literal->function_value;
    fn->return_shape = clone_shape(lit->return_shape);
    resolve_shape(program, fn->return_shape);
    fn->return_type = fn->return_shape->kind;
    fn->result = RESULT_EXPLICIT;
    fn->extra_returns = lit->extra_returns;
    fn->body = lit->body;
    int visible = lit->parameters.count - fn->extra_returns;
    for (int i = 0; i < visible; i++) {
        Parameter *param = LIST_AT(lit->parameters, Parameter, i);
        resolve_shape(program, param->shape);
        param->type = param->shape->kind;
        arena_list_push(&fn->parameters, param);
    }
    PointerList mutated_names = {0};
    for (int i = 0; i < captures->count; i++) {
        add_capture_param(checker, fn, LIST_AT(*captures, ClosureCapture, i), id, i, &mutated_names, cap_exprs, snapshot_values);
    }
    for (int i = visible; i < lit->parameters.count; i++) {
        Parameter *out_p = LIST_AT(lit->parameters, Parameter, i);
        resolve_shape(program, out_p->shape);
        out_p->type = out_p->shape->kind;
        arena_list_push(&fn->parameters, out_p);
    }
    if (mutated_names.count > 0) {
        PointerList shadowed = {0};
        for (int i = 0; i < visible; i++) {
            arena_list_push(&shadowed, (void *)LIST_AT(lit->parameters, Parameter, i)->name);
        }
        closure_rewrite_mutated_stmt(fn->body, &mutated_names, &shadowed);
    }
    fn->has_managed_values = pointer_mode(fn->return_shape) != POINTER_RAW || owned_record(fn->return_shape);
    for (int i = 0; i < fn->parameters.count; i++) {
        fn->has_managed_values |= pointer_mode(LIST_AT(fn->parameters, Parameter, i)->shape) != POINTER_RAW;
    }
    fn->managed_signature = fn->has_managed_values;
    arena_list_push(&program->functions, fn);
#ifdef RAZUM_NATIVE_FRONTEND
    if (program->declaration_names != NULL) {
        DeclarationNames *dnames = (DeclarationNames *)program->declaration_names;
        index_appended_declaration(&dnames->functions, &program->functions, offsetof(Function, name));
    }
#endif
    const char *prev_path = diagnostic_source_path;
    Checker sub = {.program = program, .function = fn};
    diagnostic_try(check_anon_body, &sub);
    fn->result = RESULT_RESOLVED;
    diagnostic_source_path = prev_path;
    return fn;
}

ValueType check_func_literal(Checker *checker, Expression *expression) {
    ClosureScan scan = closure_scan(checker, expression);
    if (scan.captures.count > 0) {
        compile_error(expression->line, expression->column,
                      "capturing closure must be bound to a local variable, called immediately, or launched with 'go func() { ... }()'");
    }
    Function *fn = hoist_closure(checker, expression, &scan.captures, NULL, false);
    fn->address_taken = fn->is_referenced = true;
    int line = expression->line, col = expression->column;
    memset(expression, 0, sizeof *expression);
    expression->kind = EXPRESSION_FUNCTION;
    expression->line = line;
    expression->column = col;
    expression->function_value = fn;
    expression->type = TYPE_FUNCTION;
    expression->shape = function_shape(fn, line, col);
    return TYPE_FUNCTION;
}

bool bind_closure_declaration(Checker *checker, Statement *statement, Expression *literal) {
    ClosureScan scan = closure_scan(checker, literal);
    if (scan.captures.count == 0) {
        return false;
    }
    ClosureBinding *binding = arena_alloc(sizeof *binding);
    binding->var_name = statement->declaration.name;
    binding->scope_depth = checker->scopes.depth;
    binding->fn = hoist_closure(checker, literal, &scan.captures, &binding->cap_exprs, true);
    if (checker->closure_bindings == NULL) {
        checker->closure_bindings = arena_alloc(sizeof *checker->closure_bindings);
    }
    arena_list_push(checker->closure_bindings, binding);
    statement->kind = STATEMENT_BLOCK;
    statement->block = (PointerList){0};
    return true;
}

bool rewrite_closure_call(Checker *checker, Expression *call) {
    if (call->call.callee != NULL && call->call.callee->is_func_literal) {
        ClosureScan scan = closure_scan(checker, call->call.callee);
        PointerList cap_exprs = {0};
        Function *fn = hoist_closure(checker, call->call.callee, &scan.captures, &cap_exprs, false);
        for (int i = 0; i < cap_exprs.count; i++) {
            arena_list_push(&call->call.arguments, cap_exprs.items[i]);
        }
        call->call.callee = NULL;
        call->call.name = fn->name;
        return true;
    }
    if (checker->closure_bindings == NULL || call->call.callee != NULL || call->call.name == NULL) {
        return false;
    }
    for (int i = checker->closure_bindings->count - 1; i >= 0; i--) {
        ClosureBinding *b = LIST_AT(*checker->closure_bindings, ClosureBinding, i);
        if (strcmp(b->var_name, call->call.name) == 0 && b->scope_depth <= checker->scopes.depth) {
            call->call.name = b->fn->name;
            for (int c = 0; c < b->cap_exprs.count; c++) {
                arena_list_push(&call->call.arguments, closure_clone_cap_arg(LIST_AT(b->cap_exprs, Expression, c), call->line, call->column));
            }
            return true;
        }
    }
    return false;
}
