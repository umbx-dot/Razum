#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static Expression *symbol_name(Symbol *symbol, int line, int column) {
    Expression *expression = new_expression(EXPRESSION_NAME, line, column);
    expression->type = symbol->type;
    expression->shape = symbol->shape;
    expression->name.name = symbol->name;
    expression->name.symbol = symbol;
    return expression;
}

static Expression *int_constant(int64_t number, int line, int column) {
    Expression *expression = new_expression(EXPRESSION_INT, line, column);
    expression->type = TYPE_INT;
    expression->int_literal.value = number;
    expression->int_literal.literal_type = TYPE_UNKNOWN;
    return expression;
}

static const char *format_helper_name(Checker *checker, Expression *item) {
    if (item->is_format) {
        compile_error(item->line, item->column, "an interpolation needs a value");
    }
    ValueType type = check_expression(checker, item);
    if (managed_array(item->shape) && item->shape->element->kind == TYPE_CHAR) {
        hoist_owned_temporary(checker, item);
        return "__rz_fmt_chars";
    }
    if (type == TYPE_STRING || (type == TYPE_ARRAY && can_store(TYPE_STRING, item)) ||
        (type == TYPE_POINTER && item->shape != NULL && item->shape->element != NULL &&
         item->shape->element->kind == TYPE_CHAR)) {
        return "__rz_fmt_string";
    }
    if (is_aggregate(type)) {
        compile_error(item->line, item->column, "formatted text cannot include %s", describe_shape(item->shape));
    }
    if (type == TYPE_POINTER) {
        compile_error(item->line, item->column, "format a pointer's address as a number with (ulong)");
    }
    switch (type) {
        case TYPE_BOOL: return "__rz_fmt_bool";
        case TYPE_CHAR: return "__rz_fmt_char";
        case TYPE_ULONG: return "__rz_fmt_ulong";
        case TYPE_FLOAT: return "__rz_fmt_float";
        case TYPE_DOUBLE: return "__rz_fmt_double";
        default: return "__rz_fmt_long";
    }
}

ValueType lower_format_value(Checker *checker, Expression *expression) {
    if (checker->hoist_target == NULL || checker->function == NULL) {
        compile_error(expression->line, expression->column, "formatted text needs a function statement");
    }
    int line = expression->line;
    int column = expression->column;
    int id = checker->temp_counter++;
    char buf_text[32];
    char used_text[32];
    const char *buf_name = arena_copy_text(buf_text, (size_t)snprintf(buf_text, sizeof buf_text, "@fmt_buf%d", id));
    const char *used_name = arena_copy_text(used_text, (size_t)snprintf(used_text, sizeof used_text, "@fmt_used%d", id));

    Shape *char_shape = new_shape(TYPE_CHAR, line, column);
    Shape *buf_shape = new_shape(TYPE_ARRAY, line, column);
    buf_shape->element = char_shape;
    buf_shape->count = -1;
    buf_shape->pointer_mode = POINTER_OWNED;

    Expression *alloc = new_expression(EXPRESSION_NEW, line, column);
    alloc->type = TYPE_ARRAY;
    alloc->shape = buf_shape;
    alloc->allocation.element = char_shape;
    alloc->allocation.count = int_constant(64, line, column);

    Symbol *buf = scopes_declare(&checker->scopes, buf_name, buf_shape, SYMBOL_LOCAL, line, column, 0);
    Statement *buf_decl = new_statement(STATEMENT_DECLARATION, line, column);
    buf_decl->declaration.name = buf_name;
    buf_decl->declaration.shape = buf_shape;
    buf_decl->declaration.type = TYPE_ARRAY;
    buf_decl->declaration.initial = alloc;
    buf_decl->declaration.symbol = buf;
    arena_list_push(checker->hoist_target, buf_decl);

    Shape *int_shape = new_shape(TYPE_INT, line, column);
    Shape *used_ptr_shape = new_shape(TYPE_POINTER, line, column);
    used_ptr_shape->element = int_shape;

    Symbol *used = scopes_declare(&checker->scopes, used_name, int_shape, SYMBOL_LOCAL, line, column, 0);
    used->address_taken = true;
    Statement *used_decl = new_statement(STATEMENT_DECLARATION, line, column);
    used_decl->declaration.name = used_name;
    used_decl->declaration.shape = int_shape;
    used_decl->declaration.type = TYPE_INT;
    used_decl->declaration.initial = int_constant(0, line, column);
    used_decl->declaration.symbol = used;
    arena_list_push(checker->hoist_target, used_decl);

    for (int index = 0; index < expression->list.count; index++) {
        Expression *item = LIST_AT(expression->list, Expression, index);
        if (item->kind == EXPRESSION_STRING && item->string.length == 0) {
            continue;
        }
        const char *helper = format_helper_name(checker, item);
        Function *target = text_helper_function(checker->program, helper);
        Expression *used_addr = new_expression(EXPRESSION_ADDRESS, item->line, item->column);
        used_addr->type = TYPE_POINTER;
        used_addr->shape = used_ptr_shape;
        used_addr->unary.operand = symbol_name(used, item->line, item->column);

        Expression *append = new_expression(EXPRESSION_CALL, item->line, item->column);
        append->type = TYPE_ARRAY;
        append->shape = target->return_shape;
        append->call.name = target->name;
        append->call.target = target;
        arena_list_push(&append->call.arguments, symbol_name(buf, item->line, item->column));
        arena_list_push(&append->call.arguments, used_addr);
        arena_list_push(&append->call.arguments, item);

        Statement *assign = new_statement(STATEMENT_ASSIGNMENT, item->line, item->column);
        assign->assignment.operator = OP_ASSIGN;
        assign->assignment.target = symbol_name(buf, item->line, item->column);
        assign->assignment.value = append;
        arena_list_push(checker->hoist_target, assign);
    }

    Function *finish = text_helper_function(checker->program, "__rz_fmt_finish");
    checker->function->has_managed_values = true;
    expression->kind = EXPRESSION_CALL;
    expression->type = TYPE_ARRAY;
    expression->shape = finish->return_shape;
    expression->is_format = false;
    memset(&expression->call, 0, sizeof expression->call);
    expression->call.name = finish->name;
    expression->call.target = finish;
    arena_list_push(&expression->call.arguments, symbol_name(buf, line, column));
    arena_list_push(&expression->call.arguments, symbol_name(used, line, column));
    return TYPE_ARRAY;
}
