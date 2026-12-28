#include "analysis/inline_internal.h"

#include <stdio.h>

#include "checking/checking.h"
#include "common/arena.h"

enum { STACK_ALLOC_MAX_ONE = 2048, STACK_ALLOC_MAX_FN = 8192 };

static bool expr_escapes_sym(const Expression *e, const Symbol *sym, bool allow_direct, bool allow_call_arg);

static bool expr_mentions_sym(const Expression *e, const Symbol *sym) {
    if (e == NULL) { return false; }
    switch (e->kind) {
        case EXPRESSION_NAME: return e->name.symbol == sym;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS: return expr_mentions_sym(e->unary.operand, sym);
        case EXPRESSION_CAST: return expr_mentions_sym(e->cast.operand, sym);
        case EXPRESSION_BINARY: return expr_mentions_sym(e->binary.left, sym) || expr_mentions_sym(e->binary.right, sym);
        case EXPRESSION_INDEX: return expr_mentions_sym(e->index.base, sym) || expr_mentions_sym(e->index.index, sym);
        case EXPRESSION_FIELD: return expr_mentions_sym(e->field.base, sym);
        case EXPRESSION_CONDITIONAL:
            return expr_mentions_sym(e->conditional.condition, sym) ||
                   expr_mentions_sym(e->conditional.when_true, sym) ||
                   expr_mentions_sym(e->conditional.when_false, sym);
        case EXPRESSION_NEW: return expr_mentions_sym(e->allocation.count, sym);
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) {
                if (expr_mentions_sym(LIST_AT(e->list, Expression, i), sym)) { return true; }
            }
            return false;
        case EXPRESSION_CALL:
            if (expr_mentions_sym(e->call.callee, sym)) { return true; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                if (expr_mentions_sym(LIST_AT(e->call.arguments, Expression, i), sym)) { return true; }
            }
            return false;
        default: return false;
    }
}

static bool stmt_escapes_sym(const Statement *s, const Symbol *sym, bool allow_call_arg) {
    if (s == NULL) { return false; }
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) {
                if (stmt_escapes_sym(LIST_AT(s->block, Statement, i), sym, allow_call_arg)) { return true; }
            }
            return false;
        case STATEMENT_DECLARATION:
            return s->declaration.symbol != sym && expr_escapes_sym(s->declaration.initial, sym, false, allow_call_arg);
        case STATEMENT_ASSIGNMENT:
            if (s->assignment.target != NULL && s->assignment.target->kind == EXPRESSION_NAME &&
                s->assignment.target->name.symbol == sym) { return true; }
            return expr_escapes_sym(s->assignment.target, sym, false, allow_call_arg) ||
                   expr_escapes_sym(s->assignment.value, sym, false, allow_call_arg);
        case STATEMENT_INCREMENT:
            return (s->increment.target != NULL && s->increment.target->kind == EXPRESSION_NAME &&
                    s->increment.target->name.symbol == sym) ||
                   expr_escapes_sym(s->increment.target, sym, false, allow_call_arg);
        case STATEMENT_IF:
            return expr_escapes_sym(s->if_statement.condition, sym, false, allow_call_arg) ||
                   stmt_escapes_sym(s->if_statement.then_branch, sym, allow_call_arg) ||
                   stmt_escapes_sym(s->if_statement.else_branch, sym, allow_call_arg);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expr_escapes_sym(s->while_statement.condition, sym, false, allow_call_arg) ||
                   stmt_escapes_sym(s->while_statement.body, sym, allow_call_arg);
        case STATEMENT_FOR:
            return stmt_escapes_sym(s->for_statement.initial, sym, allow_call_arg) ||
                   expr_escapes_sym(s->for_statement.condition, sym, false, allow_call_arg) ||
                   stmt_escapes_sym(s->for_statement.step, sym, allow_call_arg) ||
                   stmt_escapes_sym(s->for_statement.body, sym, allow_call_arg);
        case STATEMENT_SWITCH:
            if (expr_escapes_sym(s->switch_statement.value, sym, false, allow_call_arg)) { return true; }
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                if (stmt_escapes_sym(LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, sym, allow_call_arg)) { return true; }
            }
            return false;
        case STATEMENT_RETURN: return expr_escapes_sym(s->return_value, sym, false, allow_call_arg);
        case STATEMENT_CALL: return expr_escapes_sym(s->call, sym, false, allow_call_arg);
        case STATEMENT_GO: return true;
        default: return false;
    }
}

static bool param_non_escaping(const Function *fn, int param_index) {
    if (fn == NULL || fn->extern_dll != NULL || !fn->body_checked || fn->body == NULL ||
        contains_asm(fn->body) || param_index < 0 || param_index >= fn->parameters.count) { return false; }
    const Parameter *param = LIST_AT(fn->parameters, Parameter, param_index);
    if (param == NULL || param->symbol == NULL || param->symbol->address_taken ||
        pointer_mode(param->shape) == POINTER_OWNED) { return false; }
    return !stmt_escapes_sym(fn->body, param->symbol, false);
}

static bool expr_escapes_sym(const Expression *e, const Symbol *sym, bool allow_direct, bool allow_call_arg) {
    if (e == NULL) { return false; }
    switch (e->kind) {
        case EXPRESSION_NAME: return e->name.symbol == sym && (!allow_direct || e->name.moves_owner);
        case EXPRESSION_INDEX:
            return expr_escapes_sym(e->index.base, sym, true, allow_call_arg) ||
                   expr_escapes_sym(e->index.index, sym, false, allow_call_arg);
        case EXPRESSION_FIELD: return expr_escapes_sym(e->field.base, sym, true, allow_call_arg);
        case EXPRESSION_DEREF: return expr_escapes_sym(e->unary.operand, sym, true, allow_call_arg);
        case EXPRESSION_ADDRESS: return expr_mentions_sym(e->unary.operand, sym);
        case EXPRESSION_UNARY: return expr_escapes_sym(e->unary.operand, sym, false, allow_call_arg);
        case EXPRESSION_CAST: return expr_escapes_sym(e->cast.operand, sym, false, allow_call_arg);
        case EXPRESSION_BINARY: {
            bool nil_cmp = (e->binary.operator == OP_EQUAL || e->binary.operator == OP_NOT_EQUAL) &&
                           ((e->binary.left != NULL && e->binary.left->type == TYPE_POINTER && e->binary.left->shape == NULL) ||
                            (e->binary.right != NULL && e->binary.right->type == TYPE_POINTER && e->binary.right->shape == NULL));
            return expr_escapes_sym(e->binary.left, sym, nil_cmp, allow_call_arg) ||
                   expr_escapes_sym(e->binary.right, sym, nil_cmp, allow_call_arg);
        }
        case EXPRESSION_CONDITIONAL:
            return expr_escapes_sym(e->conditional.condition, sym, false, allow_call_arg) ||
                   expr_escapes_sym(e->conditional.when_true, sym, false, allow_call_arg) ||
                   expr_escapes_sym(e->conditional.when_false, sym, false, allow_call_arg);
        case EXPRESSION_NEW: return expr_escapes_sym(e->allocation.count, sym, false, allow_call_arg);
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) {
                if (expr_escapes_sym(LIST_AT(e->list, Expression, i), sym, false, allow_call_arg)) { return true; }
            }
            return false;
        case EXPRESSION_CALL:
            if (expr_escapes_sym(e->call.callee, sym, false, allow_call_arg)) { return true; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(e->call.arguments, Expression, i);
                bool safe_arg = allow_call_arg && !e->call.is_free && !e->call.shrinks_array && !e->call.is_slice && !e->call.is_append &&
                                arg != NULL && arg->kind == EXPRESSION_NAME && arg->name.symbol == sym &&
                                !arg->name.moves_owner && param_non_escaping(e->call.target, i);
                if (!safe_arg && expr_escapes_sym(arg, sym, false, allow_call_arg)) { return true; }
            }
            return false;
        default: return false;
    }
}

static bool allocation_size(const Symbol *sym, const Expression *init, int *out_bytes) {
    if (sym == NULL || init == NULL || sym->kind != SYMBOL_LOCAL || sym->address_taken || sym->is_dead ||
        sym->stack_buf_label != NULL || owned_record(sym->shape) || pointer_mode(sym->shape) != POINTER_OWNED) { return false; }
    int64_t bytes = -1;
    if (managed_array(sym->shape) && init->kind == EXPRESSION_LIST) {
        bytes = (int64_t)init->list.count * (int64_t)shape_size(sym->shape->element);
    } else if (init->kind == EXPRESSION_NEW && (managed_array(sym->shape) || (sym->type == TYPE_POINTER && !owned_record(init->allocation.element)))) {
        int64_t count = 1;
        if (init->allocation.count != NULL) {
            const Expression *lit = try_fold_integer(init->allocation.count);
            if (lit == NULL || lit->kind != EXPRESSION_INT || lit->int_literal.too_large ||
                lit->int_literal.value < 0 || lit->int_literal.value > STACK_ALLOC_MAX_ONE) { return false; }
            count = lit->int_literal.value;
        }
        bytes = count * (int64_t)shape_size(init->allocation.element);
    }
    if (bytes < 0 || bytes > STACK_ALLOC_MAX_ONE) { return false; }
    *out_bytes = bytes > 0 ? (int)((bytes + 7) & ~7) : 8;
    return true;
}

static void promote_stmt(const Function *fn, Statement *s, int *used_bytes, int *buf_id) {
    if (s == NULL) { return; }
    if (s->kind == STATEMENT_BLOCK) {
        for (int i = 0; i < s->block.count; i++) { promote_stmt(fn, LIST_AT(s->block, Statement, i), used_bytes, buf_id); }
    } else if (s->kind == STATEMENT_IF) {
        promote_stmt(fn, s->if_statement.then_branch, used_bytes, buf_id);
        promote_stmt(fn, s->if_statement.else_branch, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_WHILE || s->kind == STATEMENT_DO) {
        promote_stmt(fn, s->while_statement.body, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_FOR) {
        promote_stmt(fn, s->for_statement.initial, used_bytes, buf_id);
        promote_stmt(fn, s->for_statement.body, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_SWITCH) {
        for (int i = 0; i < s->switch_statement.cases.count; i++) {
            promote_stmt(fn, LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, used_bytes, buf_id);
        }
    } else if (s->kind == STATEMENT_DECLARATION) {
        Symbol *sym = s->declaration.symbol;
        Expression *init = s->declaration.initial;
        int bytes = 0;
        if (!allocation_size(sym, init, &bytes) || *used_bytes + bytes > STACK_ALLOC_MAX_FN || stmt_escapes_sym(fn->body, sym, true)) { return; }
        char text[32];
        int len = snprintf(text, sizeof text, ".@sbuf%d", (*buf_id)++);
        sym->stack_buf_label = arena_copy_text(text, (size_t)len);
        sym->stack_buf_size = bytes;
        if (init->kind == EXPRESSION_NEW) { init->allocation.stack_symbol = sym; }
        *used_bytes += bytes;
    }
}

void escape_alloc_program(Program *program) {
    if (program == NULL || !program->optimize || program->cpu != TARGET_CPU_X64) { return; }
    for (int i = 0; i < program->functions.count; i++) {
        Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->body_checked && fn->body != NULL && fn->extern_dll == NULL && !contains_asm(fn->body)) {
            int used_bytes = 0, buf_id = 0;
            promote_stmt(fn, fn->body, &used_bytes, &buf_id);
        }
    }
}
