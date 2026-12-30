#include "checking/checking.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"

static Statement *clone_defer_stmt(const Statement *source);

static Expression *clone_defer_expr(const Expression *source) {
    if (source == NULL) {
        return NULL;
    }
    Expression *copy = new_expression(source->kind, source->line, source->column);
    copy->is_format = source->is_format;
    copy->is_multi_out_arg = source->is_multi_out_arg;
    copy->is_try = source->is_try;
    copy->is_func_literal = source->is_func_literal;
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
            copy->call.callee = clone_defer_expr(source->call.callee);
            for (int i = 0; i < source->call.arguments.count; i++) {
                arena_list_push(&copy->call.arguments, clone_defer_expr(LIST_AT(source->call.arguments, Expression, i)));
            }
            for (int i = 0; i < source->call.type_args.count; i++) {
                arena_list_push(&copy->call.type_args, clone_shape(LIST_AT(source->call.type_args, Shape, i)));
            }
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            copy->unary.operator = source->unary.operator;
            copy->unary.operand = clone_defer_expr(source->unary.operand);
            break;
        case EXPRESSION_BINARY:
            copy->binary.operator = source->binary.operator;
            copy->binary.left = clone_defer_expr(source->binary.left);
            copy->binary.right = clone_defer_expr(source->binary.right);
            break;
        case EXPRESSION_CAST:
            copy->cast.target = source->cast.target;
            copy->cast.shape = clone_shape(source->cast.shape);
            copy->cast.operand = clone_defer_expr(source->cast.operand);
            break;
        case EXPRESSION_NEW:
            copy->allocation.element = clone_shape(source->allocation.element);
            copy->allocation.count = clone_defer_expr(source->allocation.count);
            copy->allocation.checked = source->allocation.checked;
            break;
        case EXPRESSION_SIZEOF:
            copy->size_of = clone_shape(source->size_of);
            break;
        case EXPRESSION_INDEX:
            copy->index.base = clone_defer_expr(source->index.base);
            copy->index.index = clone_defer_expr(source->index.index);
            break;
        case EXPRESSION_FIELD:
            copy->field.base = clone_defer_expr(source->field.base);
            copy->field.name = source->field.name;
            break;
        case EXPRESSION_LIST:
            if (source->shape != NULL) {
                copy->shape = clone_shape(source->shape);
            }
            for (int i = 0; i < source->list.count; i++) {
                arena_list_push(&copy->list, clone_defer_expr(LIST_AT(source->list, Expression, i)));
            }
            break;
        case EXPRESSION_CONDITIONAL:
            copy->conditional.condition = clone_defer_expr(source->conditional.condition);
            copy->conditional.when_true = clone_defer_expr(source->conditional.when_true);
            copy->conditional.when_false = clone_defer_expr(source->conditional.when_false);
            break;
        case EXPRESSION_FUNCTION:
            copy->function_value = source->function_value;
            break;
        case EXPRESSION_TYPE_ASSERT:
            copy->type_assert.operand = clone_defer_expr(source->type_assert.operand);
            copy->type_assert.target = clone_shape(source->type_assert.target);
            break;
    }
    return copy;
}

static Statement *clone_defer_stmt(const Statement *source) {
    if (source == NULL) {
        return NULL;
    }
    Statement *copy = new_statement(source->kind, source->line, source->column);
    copy->is_unsafe = source->is_unsafe;
    for (int i = 0; i < source->extra_return_values.count; i++) {
        arena_list_push(&copy->extra_return_values, clone_defer_expr(LIST_AT(source->extra_return_values, Expression, i)));
    }
    switch (source->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < source->block.count; i++) {
                arena_list_push(&copy->block, clone_defer_stmt(LIST_AT(source->block, Statement, i)));
            }
            break;
        case STATEMENT_DECLARATION:
            copy->declaration.type = source->declaration.type;
            copy->declaration.shape = clone_shape(source->declaration.shape);
            copy->declaration.name = source->declaration.name;
            copy->declaration.initial = clone_defer_expr(source->declaration.initial);
            copy->declaration.is_const = source->declaration.is_const;
            copy->declaration.inferred = source->declaration.inferred;
            copy->declaration.is_readonly = source->declaration.is_readonly;
            copy->declaration.array_view = source->declaration.array_view;
            break;
        case STATEMENT_ASSIGNMENT:
            copy->assignment.target = clone_defer_expr(source->assignment.target);
            copy->assignment.operator = source->assignment.operator;
            copy->assignment.value = clone_defer_expr(source->assignment.value);
            break;
        case STATEMENT_INCREMENT:
            copy->increment.target = clone_defer_expr(source->increment.target);
            copy->increment.is_increment = source->increment.is_increment;
            break;
        case STATEMENT_IF:
            copy->if_statement.condition = clone_defer_expr(source->if_statement.condition);
            copy->if_statement.then_branch = clone_defer_stmt(source->if_statement.then_branch);
            copy->if_statement.else_branch = clone_defer_stmt(source->if_statement.else_branch);
            break;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            copy->while_statement.condition = clone_defer_expr(source->while_statement.condition);
            copy->while_statement.body = clone_defer_stmt(source->while_statement.body);
            break;
        case STATEMENT_FOR:
            copy->for_statement.initial = clone_defer_stmt(source->for_statement.initial);
            copy->for_statement.condition = clone_defer_expr(source->for_statement.condition);
            copy->for_statement.step = clone_defer_stmt(source->for_statement.step);
            copy->for_statement.body = clone_defer_stmt(source->for_statement.body);
            copy->for_statement.iterable = clone_defer_expr(source->for_statement.iterable);
            copy->for_statement.element_name = source->for_statement.element_name;
            copy->for_statement.index_name = source->for_statement.index_name;
            break;
        case STATEMENT_SWITCH:
            copy->switch_statement.is_select = source->switch_statement.is_select;
            copy->switch_statement.value = clone_defer_expr(source->switch_statement.value);
            for (int i = 0; i < source->switch_statement.cases.count; i++) {
                const SwitchCase *src_case = LIST_AT(source->switch_statement.cases, SwitchCase, i);
                SwitchCase *dst_case = arena_alloc(sizeof *dst_case);
                *dst_case = *src_case;
                dst_case->values = (PointerList){0};
                for (int v = 0; v < src_case->values.count; v++) {
                    arena_list_push(&dst_case->values, clone_defer_expr(LIST_AT(src_case->values, Expression, v)));
                }
                dst_case->body = clone_defer_stmt(src_case->body);
                arena_list_push(&copy->switch_statement.cases, dst_case);
            }
            break;
        case STATEMENT_MULTI_BIND:
            copy->multi_bind.is_declare = source->multi_bind.is_declare;
            for (int i = 0; i < source->multi_bind.targets.count; i++) {
                arena_list_push(&copy->multi_bind.targets, source->multi_bind.targets.items[i]);
            }
            copy->multi_bind.call = clone_defer_expr(source->multi_bind.call);
            break;
        case STATEMENT_RETURN:
            copy->return_value = clone_defer_expr(source->return_value);
            break;
        case STATEMENT_CALL:
            copy->call = clone_defer_expr(source->call);
            break;
        case STATEMENT_ASM:
            copy->asm_text = source->asm_text;
            break;
        case STATEMENT_DEFER:
            copy->defer_body = clone_defer_stmt(source->defer_body);
            break;
        case STATEMENT_GO:
            copy->go_statement.os_thread = source->go_statement.os_thread;
            copy->go_statement.is_scope = source->go_statement.is_scope;
            copy->go_statement.call = clone_defer_expr(source->go_statement.call);
            copy->go_statement.body = clone_defer_stmt(source->go_statement.body);
            for (int i = 0; i < source->go_statement.parameters.count; i++) {
                const Parameter *src = LIST_AT(source->go_statement.parameters, Parameter, i);
                Parameter *param = arena_alloc(sizeof *param);
                *param = *src;
                param->shape = clone_shape(src->shape);
                arena_list_push(&copy->go_statement.parameters, param);
            }
            for (int i = 0; i < source->go_statement.arguments.count; i++) {
                arena_list_push(&copy->go_statement.arguments, clone_defer_expr(LIST_AT(source->go_statement.arguments, Expression, i)));
            }
            break;
        case STATEMENT_BREAK:
        case STATEMENT_CONTINUE:
            break;
    }
    return copy;
}

Statement *defer_save_return(Checker *checker, Statement *ret_stmt) {
    Expression *value = ret_stmt->return_value;
    if (value == NULL || value->kind == EXPRESSION_INT ||
        value->kind == EXPRESSION_DOUBLE || value->kind == EXPRESSION_STRING) {
        return NULL;
    }
    if (value->kind == EXPRESSION_NAME && value->name.name != NULL &&
        strncmp(value->name.name, "@try_", 5) == 0) {
        return NULL;
    }
    char buffer[32];
    snprintf(buffer, sizeof buffer, "@defer_ret_%d", checker->temp_counter++);
    const char *temp_name = arena_copy_text(buffer, strlen(buffer));
    Statement *decl = new_statement(STATEMENT_DECLARATION, ret_stmt->line, ret_stmt->column);
    decl->declaration.name = temp_name;
    decl->declaration.initial = value;
    Function *fn = checker->function;
    if (fn->return_type != TYPE_VOID && fn->return_type != TYPE_UNKNOWN && fn->return_shape != NULL) {
        Shape *copy = clone_shape(fn->return_shape);
        decl->declaration.shape = copy;
        decl->declaration.type = copy->kind;
    } else {
        decl->declaration.type = TYPE_UNKNOWN;
        decl->declaration.inferred = true;
    }
    Expression *ref = new_expression(EXPRESSION_NAME, ret_stmt->line, ret_stmt->column);
    ref->name.name = temp_name;
    ret_stmt->return_value = ref;
    return decl;
}

void emit_active_defers(Checker *checker, PointerList *out, int target_base) {
    PointerList saved = checker->defer_stack;
    int saved_break = checker->defer_break_base;
    int saved_continue = checker->defer_continue_base;
    PointerList *saved_hoist = checker->hoist_target;
    for (int i = saved.count - 1; i >= target_base; i--) {
        Statement *clone = clone_defer_stmt(LIST_AT(saved, Statement, i));
        PointerList pending = {0};
        checker->defer_stack = (PointerList){0};
        checker->defer_break_base = 0;
        checker->defer_continue_base = 0;
        checker->hoist_target = &pending;
        check_statement_safely(checker, clone);
        checker->hoist_target = saved_hoist;
        for (int p = 0; p < pending.count; p++) {
            arena_list_push(out, pending.items[p]);
        }
        arena_list_push(out, clone);
    }
    checker->defer_stack = saved;
    checker->defer_break_base = saved_break;
    checker->defer_continue_base = saved_continue;
    checker->hoist_target = saved_hoist;
}

void lower_defer(Function *function) {
    (void)function;
}
