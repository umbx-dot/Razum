#include "checking/checking.h"

#include "common/arena.h"

static Expression *clone_expression(const Expression *source);
static Statement *clone_statement(const Statement *source);

Shape *clone_shape(const Shape *source) {
    if (source == NULL) {
        return NULL;
    }
    Shape *copy = arena_alloc(sizeof *copy);
    *copy = *source;
    copy->element = clone_shape(source->element);
    copy->result = clone_shape(source->result);
    copy->count_expression = clone_expression(source->count_expression);
    copy->parameters = (PointerList){0};
    for (int i = 0; i < source->parameters.count; i++) {
        arena_list_push(&copy->parameters, clone_shape(LIST_AT(source->parameters, Shape, i)));
    }
    return copy;
}

static Expression *clone_expression(const Expression *source) {
    if (source == NULL) {
        return NULL;
    }
    Expression *copy = new_expression(source->kind, source->line, source->column);
    copy->is_format = source->is_format;
    copy->literal_keys = source->literal_keys;
    switch (source->kind) {
        case EXPRESSION_INT:
            copy->int_literal = source->int_literal;
            break;
        case EXPRESSION_DOUBLE:
            copy->double_literal = source->double_literal;
            break;
        case EXPRESSION_STRING:
            copy->string = source->string;
            break;
        case EXPRESSION_NAME:
            copy->name.name = source->name.name;
            break;
        case EXPRESSION_CALL:
            copy->call.name = source->call.name;
            copy->call.callee = clone_expression(source->call.callee);
            for (int i = 0; i < source->call.arguments.count; i++) {
                arena_list_push(&copy->call.arguments, clone_expression(LIST_AT(source->call.arguments, Expression, i)));
            }
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            copy->unary.operator = source->unary.operator;
            copy->unary.operand = clone_expression(source->unary.operand);
            break;
        case EXPRESSION_BINARY:
            copy->binary.operator = source->binary.operator;
            copy->binary.left = clone_expression(source->binary.left);
            copy->binary.right = clone_expression(source->binary.right);
            break;
        case EXPRESSION_CAST:
            copy->cast.target = source->cast.target;
            copy->cast.shape = clone_shape(source->cast.shape);
            copy->cast.operand = clone_expression(source->cast.operand);
            break;
        case EXPRESSION_NEW:
            copy->allocation.element = clone_shape(source->allocation.element);
            copy->allocation.count = clone_expression(source->allocation.count);
            copy->allocation.checked = source->allocation.checked;
            break;
        case EXPRESSION_SIZEOF:
            copy->size_of = clone_shape(source->size_of);
            break;
        case EXPRESSION_INDEX:
            copy->index.base = clone_expression(source->index.base);
            copy->index.index = clone_expression(source->index.index);
            break;
        case EXPRESSION_FIELD:
            copy->field.base = clone_expression(source->field.base);
            copy->field.name = source->field.name;
            break;
        case EXPRESSION_LIST:
            if (source->shape != NULL && source->shape->kind == TYPE_STRUCT) {
                copy->shape = clone_shape(source->shape);
            }
            for (int i = 0; i < source->list.count; i++) {
                arena_list_push(&copy->list, clone_expression(LIST_AT(source->list, Expression, i)));
            }
            break;
        case EXPRESSION_CONDITIONAL:
            copy->conditional.condition = clone_expression(source->conditional.condition);
            copy->conditional.when_true = clone_expression(source->conditional.when_true);
            copy->conditional.when_false = clone_expression(source->conditional.when_false);
            break;
        case EXPRESSION_FUNCTION:
            copy->function_value = source->function_value;
            break;
    }
    return copy;
}

static Statement *clone_statement(const Statement *source) {
    if (source == NULL) {
        return NULL;
    }
    Statement *copy = new_statement(source->kind, source->line, source->column);
    copy->is_unsafe = source->is_unsafe;
    for (int i = 0; i < source->extra_return_values.count; i++) {
        arena_list_push(&copy->extra_return_values, clone_expression(LIST_AT(source->extra_return_values, Expression, i)));
    }
    switch (source->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < source->block.count; i++) {
                arena_list_push(&copy->block, clone_statement(LIST_AT(source->block, Statement, i)));
            }
            break;
        case STATEMENT_DECLARATION:
            copy->declaration.type = source->declaration.type;
            copy->declaration.shape = clone_shape(source->declaration.shape);
            copy->declaration.name = source->declaration.name;
            copy->declaration.initial = clone_expression(source->declaration.initial);
            copy->declaration.is_const = source->declaration.is_const;
            copy->declaration.inferred = source->declaration.inferred;
            copy->declaration.is_readonly = source->declaration.is_readonly;
            copy->declaration.array_view = source->declaration.array_view;
            break;
        case STATEMENT_ASSIGNMENT:
            copy->assignment.target = clone_expression(source->assignment.target);
            copy->assignment.operator = source->assignment.operator;
            copy->assignment.value = clone_expression(source->assignment.value);
            break;
        case STATEMENT_INCREMENT:
            copy->increment.target = clone_expression(source->increment.target);
            copy->increment.is_increment = source->increment.is_increment;
            break;
        case STATEMENT_IF:
            copy->if_statement.condition = clone_expression(source->if_statement.condition);
            copy->if_statement.then_branch = clone_statement(source->if_statement.then_branch);
            copy->if_statement.else_branch = clone_statement(source->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            copy->while_statement.condition = clone_expression(source->while_statement.condition);
            copy->while_statement.body = clone_statement(source->while_statement.body);
            break;
        case STATEMENT_FOR:
            copy->for_statement.initial = clone_statement(source->for_statement.initial);
            copy->for_statement.condition = clone_expression(source->for_statement.condition);
            copy->for_statement.step = clone_statement(source->for_statement.step);
            copy->for_statement.body = clone_statement(source->for_statement.body);
            copy->for_statement.iterable = clone_expression(source->for_statement.iterable);
            copy->for_statement.element_name = source->for_statement.element_name;
            copy->for_statement.index_name = source->for_statement.index_name;
            break;
        case STATEMENT_SWITCH:
            copy->switch_statement.value = clone_expression(source->switch_statement.value);
            for (int i = 0; i < source->switch_statement.cases.count; i++) {
                const SwitchCase *src_case = LIST_AT(source->switch_statement.cases, SwitchCase, i);
                SwitchCase *dst_case = arena_alloc(sizeof *dst_case);
                dst_case->is_default = src_case->is_default;
                dst_case->line = src_case->line;
                dst_case->column = src_case->column;
                for (int v = 0; v < src_case->values.count; v++) {
                    arena_list_push(&dst_case->values, clone_expression(LIST_AT(src_case->values, Expression, v)));
                }
                dst_case->body = clone_statement(src_case->body);
                arena_list_push(&copy->switch_statement.cases, dst_case);
            }
            break;
        case STATEMENT_MULTI_BIND:
            copy->multi_bind.is_declare = source->multi_bind.is_declare;
            for (int i = 0; i < source->multi_bind.targets.count; i++) {
                arena_list_push(&copy->multi_bind.targets, source->multi_bind.targets.items[i]);
            }
            copy->multi_bind.call = clone_expression(source->multi_bind.call);
            break;
        case STATEMENT_RETURN:
            copy->return_value = clone_expression(source->return_value);
            break;
        case STATEMENT_CALL:
            copy->call = clone_expression(source->call);
            break;
        case STATEMENT_ASM:
            copy->asm_text = source->asm_text;
            break;
        case STATEMENT_DEFER:
            copy->defer_body = clone_statement(source->defer_body);
            break;
        case STATEMENT_GO:
            copy->go_statement.os_thread = source->go_statement.os_thread;
            copy->go_statement.is_scope = source->go_statement.is_scope;
            copy->go_statement.call = clone_expression(source->go_statement.call);
            copy->go_statement.body = clone_statement(source->go_statement.body);
            for (int i = 0; i < source->go_statement.parameters.count; i++) {
                const Parameter *src = LIST_AT(source->go_statement.parameters, Parameter, i);
                Parameter *param = arena_alloc(sizeof *param);
                *param = *src;
                param->shape = clone_shape(src->shape);
                arena_list_push(&copy->go_statement.parameters, param);
            }
            for (int i = 0; i < source->go_statement.arguments.count; i++) {
                arena_list_push(&copy->go_statement.arguments, clone_expression(LIST_AT(source->go_statement.arguments, Expression, i)));
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            break;
    }
    return copy;
}

Function *clone_function_ast(const Function *source, const char *name, Shape **param_shapes) {
    Function *copy = arena_alloc(sizeof *copy);
    copy->name = name;
    copy->return_shape = clone_shape(source->return_shape);
    copy->return_type = copy->return_shape->kind;
    copy->result = source->result;
    copy->borrow_source = source->borrow_source;
    copy->line = source->line;
    copy->column = source->column;
    copy->end_line = source->end_line;
    copy->source_path = source->source_path;
    copy->source_text = source->source_text;
    copy->is_library = source->is_library;
    copy->checked_memory = source->checked_memory;
    copy->extra_returns = source->extra_returns;
    for (int i = 0; i < source->parameters.count; i++) {
        const Parameter *src = LIST_AT(source->parameters, Parameter, i);
        Parameter *param = arena_alloc(sizeof *param);
        param->name = src->name;
        param->line = src->line;
        param->column = src->column;
        param->shape = param_shapes[i] != NULL ? param_shapes[i] : clone_shape(src->shape);
        param->type = param->shape->kind;
        arena_list_push(&copy->parameters, param);
    }
    copy->body = clone_statement(source->body);
    return copy;
}
