#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

int visible_parameter_count(const Function *function) {
    return function->parameters.count - function->extra_returns - (function->sret_shape != NULL ? 1 : 0);
}

void prepare_struct_return(Function *function) {
    if (function == NULL || function->sret_shape != NULL) {
        return;
    }
    if (function->return_type != TYPE_STRUCT || owned_record(function->return_shape)) {
        return;
    }
    if (function->extern_dll != NULL || function->is_exported) {
        compile_error(function->line, function->column,
                      "foreign or exported functions cannot return a struct by value; pass a pointer parameter");
    }
    Shape *sret = function->return_shape;
    function->sret_shape = sret;
    Shape *ptr = new_shape(TYPE_POINTER, sret->line, sret->column);
    ptr->element = sret;
    Parameter *param = arena_alloc(sizeof *param);
    param->name = "@sret";
    param->shape = ptr;
    param->type = TYPE_POINTER;
    param->line = sret->line;
    param->column = sret->column;
    arena_list_push(&function->parameters, param);
    function->return_shape = new_shape(TYPE_VOID, function->line, function->column);
    function->return_type = TYPE_VOID;
}

static Expression *zero_field_expr(const Shape *shape, int line, int col) {
    if (shape->kind == TYPE_STRUCT || (shape->kind == TYPE_ARRAY && shape->count >= 0)) {
        return new_expression(EXPRESSION_LIST, line, col);
    }
    if (shape->kind == TYPE_FLOAT || shape->kind == TYPE_DOUBLE) {
        Expression *d = new_expression(EXPRESSION_DOUBLE, line, col);
        if (shape->kind == TYPE_DOUBLE) { return d; }
        Expression *cast = new_expression(EXPRESSION_CAST, line, col);
        cast->cast.shape = clone_shape(shape);
        cast->cast.target = TYPE_FLOAT;
        cast->cast.operand = d;
        return cast;
    }
    if (shape->kind == TYPE_STRING) {
        Expression *s = new_expression(EXPRESSION_STRING, line, col);
        s->string.bytes = "";
        return s;
    }
    if (shape->kind == TYPE_POINTER || shape->kind == TYPE_FUNCTION ||
        (shape->kind == TYPE_ARRAY && shape->count < 0)) {
        Expression *p = new_expression(EXPRESSION_INT, line, col);
        p->int_literal.literal_type = TYPE_POINTER;
        return p;
    }
    if (shape->enumeration != NULL) {
        Expression *z = new_expression(EXPRESSION_INT, line, col);
        Expression *cast = new_expression(EXPRESSION_CAST, line, col);
        cast->cast.shape = clone_shape(shape);
        cast->cast.target = shape->kind;
        cast->cast.operand = z;
        return cast;
    }
    Expression *z = new_expression(EXPRESSION_INT, line, col);
    z->int_literal.literal_type = shape->kind;
    return z;
}

void normalize_named_struct_fields(const StructType *structure, Expression *list) {
    if (list->named_fields == NULL) {
        return;
    }
    int nfields = structure->fields.count;
    Expression **ordered = arena_alloc((size_t)(nfields > 0 ? nfields : 1) * sizeof *ordered);
    for (int i = 0; i < list->named_fields->count; i++) {
        const char *fname = LIST_AT(*list->named_fields, char, i);
        Expression *fval = LIST_AT(list->list, Expression, i);
        int found = -1;
        for (int j = 0; j < nfields; j++) {
            if (strcmp(LIST_AT(structure->fields, Field, j)->name, fname) == 0) {
                found = j;
                break;
            }
        }
        if (found < 0) {
            compile_error(fval->line, fval->column, "struct '%s' has no field named '%s'", structure->name, fname);
        }
        if (ordered[found] != NULL) {
            compile_error(fval->line, fval->column, "field '%s' initialized more than once in '%s'", fname, structure->name);
        }
        ordered[found] = fval;
    }
    PointerList rebuilt = {0};
    for (int j = 0; j < nfields; j++) {
        arena_list_push(&rebuilt, ordered[j] != NULL ? ordered[j]
            : zero_field_expr(LIST_AT(structure->fields, Field, j)->shape, list->line, list->column));
    }
    list->list = rebuilt;
    list->named_fields = NULL;
}

void hoist_sret_call(Checker *checker, Expression *call, Function *function) {
    if (checker->hoist_target == NULL || checker->function == NULL) {
        compile_error(call->line, call->column, "cannot call struct-returning function '%s' in this expression context",
                      function->name);
    }
    char buf[32];
    int len = snprintf(buf, sizeof buf, "@sret_%d", checker->temp_counter++);
    const char *tmp_name = arena_copy_text(buf, (size_t)len);
    Shape *sret = clone_shape(function->sret_shape);
    Symbol *sym = scopes_declare(&checker->scopes, tmp_name, sret, SYMBOL_LOCAL, call->line, call->column, 0);
    sym->is_multi_return = true;
    Statement *decl = new_statement(STATEMENT_DECLARATION, call->line, call->column);
    decl->declaration.name = tmp_name;
    decl->declaration.shape = sret;
    decl->declaration.type = TYPE_STRUCT;
    decl->declaration.symbol = sym;
    arena_list_push(checker->hoist_target, decl);

    Expression *ref = new_expression(EXPRESSION_NAME, call->line, call->column);
    ref->name.name = tmp_name;
    ref->name.symbol = sym;
    ref->type = TYPE_STRUCT;
    ref->shape = sret;
    Shape *ptr_shape = new_shape(TYPE_POINTER, call->line, call->column);
    ptr_shape->element = sret;
    Expression *addr = new_expression(EXPRESSION_ADDRESS, call->line, call->column);
    addr->unary.operand = ref;
    addr->type = TYPE_POINTER;
    addr->shape = ptr_shape;
    addr->is_multi_out_arg = true;
    sym->address_taken = true;
    arena_list_push(&call->call.arguments, addr);

    Expression *call_copy = new_expression(EXPRESSION_CALL, call->line, call->column);
    *call_copy = *call;
    call_copy->type = TYPE_VOID;
    call_copy->shape = function->return_shape;
    Statement *call_stmt = new_statement(STATEMENT_CALL, call->line, call->column);
    call_stmt->call = call_copy;
    arena_list_push(checker->hoist_target, call_stmt);

    int line = call->line;
    int col = call->column;
    memset(call, 0, sizeof *call);
    call->kind = EXPRESSION_NAME;
    call->line = line;
    call->column = col;
    call->type = TYPE_STRUCT;
    call->shape = sret;
    call->name.name = tmp_name;
    call->name.symbol = sym;
}

ValueType check_struct_literal_expr(Checker *checker, Expression *list) {
    if (checker->hoist_target == NULL || checker->function == NULL) {
        compile_error(list->line, list->column, "struct literal cannot be used in this expression context");
    }
    Shape *shape = (Shape *)list->shape;
    resolve_shape(checker->program, shape);
    if (shape->kind != TYPE_STRUCT || shape->structure == NULL) {
        compile_error(list->line, list->column, "'%s' is not a struct type",
                      shape->struct_name != NULL ? shape->struct_name : describe_shape(shape));
    }
    Expression *copy = new_expression(EXPRESSION_LIST, list->line, list->column);
    *copy = *list;
    copy->shape = shape;
    char buf[32];
    int len = snprintf(buf, sizeof buf, "@slit_%d", checker->temp_counter++);
    const char *tmp_name = arena_copy_text(buf, (size_t)len);
    check_initial_value(checker, shape, copy, tmp_name);
    Symbol *sym = scopes_declare(&checker->scopes, tmp_name, shape, SYMBOL_LOCAL, list->line, list->column, 0);
    sym->is_multi_return = true;
    Statement *decl = new_statement(STATEMENT_DECLARATION, list->line, list->column);
    decl->declaration.name = tmp_name;
    decl->declaration.shape = shape;
    decl->declaration.type = TYPE_STRUCT;
    decl->declaration.initial = copy;
    decl->declaration.symbol = sym;
    arena_list_push(checker->hoist_target, decl);

    int line = list->line;
    int col = list->column;
    memset(list, 0, sizeof *list);
    list->kind = EXPRESSION_NAME;
    list->line = line;
    list->column = col;
    list->type = TYPE_STRUCT;
    list->shape = shape;
    list->name.name = tmp_name;
    list->name.symbol = sym;
    return TYPE_STRUCT;
}
