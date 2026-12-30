#include "analysis/inline_internal.h"

#include <stdio.h>

#include "checking/checking.h"
#include "common/arena.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

enum { STACK_ALLOC_MAX_ONE = 4096, STACK_ALLOC_MAX_FN = 16384 };

static bool expr_escapes_sym(const Expression *e, const Symbol *sym, const IpaTable *ipa, bool allow_direct, bool allow_call_arg);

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

static bool stmt_escapes_sym(const Statement *s, const Symbol *sym, const IpaTable *ipa, bool allow_call_arg) {
    if (s == NULL) { return false; }
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) {
                if (stmt_escapes_sym(LIST_AT(s->block, Statement, i), sym, ipa, allow_call_arg)) { return true; }
            }
            return false;
        case STATEMENT_DECLARATION:
            return s->declaration.symbol != sym && expr_escapes_sym(s->declaration.initial, sym, ipa, false, allow_call_arg);
        case STATEMENT_ASSIGNMENT:
            if (s->assignment.target != NULL && s->assignment.target->kind == EXPRESSION_NAME &&
                s->assignment.target->name.symbol == sym) { return true; }
            return expr_escapes_sym(s->assignment.target, sym, ipa, false, allow_call_arg) ||
                   expr_escapes_sym(s->assignment.value, sym, ipa, false, allow_call_arg);
        case STATEMENT_INCREMENT:
            return (s->increment.target != NULL && s->increment.target->kind == EXPRESSION_NAME &&
                    s->increment.target->name.symbol == sym) ||
                   expr_escapes_sym(s->increment.target, sym, ipa, false, allow_call_arg);
        case STATEMENT_IF:
            return expr_escapes_sym(s->if_statement.condition, sym, ipa, false, allow_call_arg) ||
                   stmt_escapes_sym(s->if_statement.then_branch, sym, ipa, allow_call_arg) ||
                   stmt_escapes_sym(s->if_statement.else_branch, sym, ipa, allow_call_arg);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expr_escapes_sym(s->while_statement.condition, sym, ipa, false, allow_call_arg) ||
                   stmt_escapes_sym(s->while_statement.body, sym, ipa, allow_call_arg);
        case STATEMENT_FOR:
            return stmt_escapes_sym(s->for_statement.initial, sym, ipa, allow_call_arg) ||
                   expr_escapes_sym(s->for_statement.condition, sym, ipa, false, allow_call_arg) ||
                   stmt_escapes_sym(s->for_statement.step, sym, ipa, allow_call_arg) ||
                   stmt_escapes_sym(s->for_statement.body, sym, ipa, allow_call_arg);
        case STATEMENT_SWITCH:
            if (expr_escapes_sym(s->switch_statement.value, sym, ipa, false, allow_call_arg)) { return true; }
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                if (stmt_escapes_sym(LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, sym, ipa, allow_call_arg)) { return true; }
            }
            return false;
        case STATEMENT_RETURN: return expr_escapes_sym(s->return_value, sym, ipa, false, allow_call_arg);
        case STATEMENT_CALL: return expr_escapes_sym(s->call, sym, ipa, false, allow_call_arg);
        case STATEMENT_GO: return true;
        default: return false;
    }
}

static bool param_non_escaping(const Function *fn, const IpaTable *ipa, int param_index) {
    if (ipa != NULL && ipa_param_non_escaping(ipa, fn, param_index)) { return true; }
    if (fn == NULL || fn->extern_dll != NULL || !fn->body_checked || fn->body == NULL ||
        contains_asm(fn->body) || param_index < 0 || param_index >= fn->parameters.count) { return false; }
    const Parameter *param = LIST_AT(fn->parameters, Parameter, param_index);
    if (param == NULL || param->symbol == NULL || param->symbol->address_taken ||
        pointer_mode(param->shape) == POINTER_OWNED) { return false; }
    return !stmt_escapes_sym(fn->body, param->symbol, NULL, false);
}

static bool expr_escapes_sym(const Expression *e, const Symbol *sym, const IpaTable *ipa, bool allow_direct, bool allow_call_arg) {
    if (e == NULL) { return false; }
    switch (e->kind) {
        case EXPRESSION_NAME: return e->name.symbol == sym && (!allow_direct || e->name.moves_owner);
        case EXPRESSION_INDEX:
            return expr_escapes_sym(e->index.base, sym, ipa, true, allow_call_arg) ||
                   expr_escapes_sym(e->index.index, sym, ipa, false, allow_call_arg);
        case EXPRESSION_FIELD: return expr_escapes_sym(e->field.base, sym, ipa, true, allow_call_arg);
        case EXPRESSION_DEREF: return expr_escapes_sym(e->unary.operand, sym, ipa, true, allow_call_arg);
        case EXPRESSION_ADDRESS: return expr_mentions_sym(e->unary.operand, sym);
        case EXPRESSION_UNARY: return expr_escapes_sym(e->unary.operand, sym, ipa, false, allow_call_arg);
        case EXPRESSION_CAST: return expr_escapes_sym(e->cast.operand, sym, ipa, false, allow_call_arg);
        case EXPRESSION_BINARY: {
            bool nil_cmp = (e->binary.operator == OP_EQUAL || e->binary.operator == OP_NOT_EQUAL) &&
                           ((e->binary.left != NULL && e->binary.left->type == TYPE_POINTER && e->binary.left->shape == NULL) ||
                            (e->binary.right != NULL && e->binary.right->type == TYPE_POINTER && e->binary.right->shape == NULL));
            return expr_escapes_sym(e->binary.left, sym, ipa, nil_cmp, allow_call_arg) ||
                   expr_escapes_sym(e->binary.right, sym, ipa, nil_cmp, allow_call_arg);
        }
        case EXPRESSION_CONDITIONAL:
            return expr_escapes_sym(e->conditional.condition, sym, ipa, false, allow_call_arg) ||
                   expr_escapes_sym(e->conditional.when_true, sym, ipa, false, allow_call_arg) ||
                   expr_escapes_sym(e->conditional.when_false, sym, ipa, false, allow_call_arg);
        case EXPRESSION_NEW: return expr_escapes_sym(e->allocation.count, sym, ipa, false, allow_call_arg);
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) {
                if (expr_escapes_sym(LIST_AT(e->list, Expression, i), sym, ipa, false, allow_call_arg)) { return true; }
            }
            return false;
        case EXPRESSION_CALL:
            if (expr_escapes_sym(e->call.callee, sym, ipa, false, allow_call_arg)) { return true; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(e->call.arguments, Expression, i);
                bool safe_arg = allow_call_arg && !e->call.is_free && !e->call.shrinks_array && !e->call.is_slice && !e->call.is_append &&
                                arg != NULL && arg->kind == EXPRESSION_NAME && arg->name.symbol == sym &&
                                !arg->name.moves_owner && param_non_escaping(e->call.target, ipa, i);
                if (!safe_arg && expr_escapes_sym(arg, sym, ipa, false, allow_call_arg)) { return true; }
            }
            return false;
        default: return false;
    }
}

#ifndef RAZUM_NATIVE_FRONTEND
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
#endif

static void promote_stmt(const Function *fn, Statement *s, const IpaTable *ipa, int *used_bytes, int *buf_id) {
    if (s == NULL) { return; }
    if (s->kind == STATEMENT_BLOCK) {
        for (int i = 0; i < s->block.count; i++) { promote_stmt(fn, LIST_AT(s->block, Statement, i), ipa, used_bytes, buf_id); }
    } else if (s->kind == STATEMENT_IF) {
        promote_stmt(fn, s->if_statement.then_branch, ipa, used_bytes, buf_id);
        promote_stmt(fn, s->if_statement.else_branch, ipa, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_WHILE || s->kind == STATEMENT_DO) {
        promote_stmt(fn, s->while_statement.body, ipa, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_FOR) {
        promote_stmt(fn, s->for_statement.initial, ipa, used_bytes, buf_id);
        promote_stmt(fn, s->for_statement.body, ipa, used_bytes, buf_id);
    } else if (s->kind == STATEMENT_SWITCH) {
        for (int i = 0; i < s->switch_statement.cases.count; i++) {
            promote_stmt(fn, LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, ipa, used_bytes, buf_id);
        }
    } else if (s->kind == STATEMENT_DECLARATION) {
        Symbol *sym = s->declaration.symbol;
        Expression *init = s->declaration.initial;
        int bytes = 0;
#ifdef RAZUM_NATIVE_FRONTEND
        if (sym == NULL || init == NULL) { return; }
        NativeSafetyEscapeRequest req = {
            .is_local = sym->kind == SYMBOL_LOCAL ? 1 : 0,
            .address_taken = sym->address_taken ? 1 : 0,
            .is_dead = sym->is_dead ? 1 : 0,
            .has_stack_label = sym->stack_buf_label != NULL ? 1 : 0,
            .is_owned_record = owned_record(sym->shape) ? 1 : 0,
            .is_pointer_owned = pointer_mode(sym->shape) == POINTER_OWNED ? 1 : 0,
            .is_managed_array_list = (managed_array(sym->shape) && init->kind == EXPRESSION_LIST) ? 1 : 0,
            .is_new_expr = init->kind == EXPRESSION_NEW ? 1 : 0,
            .new_is_valid_kind = (init->kind == EXPRESSION_NEW && (managed_array(sym->shape) || (sym->type == TYPE_POINTER && !owned_record(init->allocation.element)))) ? 1 : 0,
            .used_bytes = *used_bytes,
            .escapes = 0,
        };
        if (req.is_managed_array_list != 0) {
            req.elem_count = init->list.count;
            req.elem_size = shape_size(sym->shape->element);
        } else if (req.new_is_valid_kind != 0) {
            int64_t count = 1;
            int32_t valid = 1;
            if (init->allocation.count != NULL) {
                const Expression *lit = try_fold_integer(init->allocation.count);
                if (lit == NULL || lit->kind != EXPRESSION_INT || lit->int_literal.too_large) {
                    valid = 0;
                } else {
                    count = lit->int_literal.value;
                }
            }
            req.count_valid = valid;
            req.elem_count = count;
            req.elem_size = shape_size(init->allocation.element);
        }
        if (rzc_safety_escape_decide(&req) == 0) { return; }
        req.escapes = stmt_escapes_sym(fn->body, sym, ipa, true) ? 1 : 0;
        if (rzc_safety_escape_decide(&req) == 0) { return; }
        bytes = req.out_bytes;
#else
        if (!allocation_size(sym, init, &bytes) || *used_bytes + bytes > STACK_ALLOC_MAX_FN || stmt_escapes_sym(fn->body, sym, ipa, true)) { return; }
#endif
        char text[32];
        int len = snprintf(text, sizeof text, ".@sbuf%d", (*buf_id)++);
        sym->stack_buf_label = arena_copy_text(text, (size_t)len);
        sym->stack_buf_size = bytes;
        if (init->kind == EXPRESSION_NEW) { init->allocation.stack_symbol = sym; }
        *used_bytes += bytes;
    }
}

void escape_alloc_program(Program *program, const IpaTable *ipa) {
    if (program == NULL || !program->optimize || program->cpu != TARGET_CPU_X64) { return; }
    for (int i = 0; i < program->functions.count; i++) {
        Function *fn = LIST_AT(program->functions, Function, i);
        if (fn->body_checked && fn->body != NULL && fn->extern_dll == NULL && !contains_asm(fn->body)) {
            int used_bytes = 0, buf_id = 0;
            promote_stmt(fn, fn->body, ipa, &used_bytes, &buf_id);
        }
    }
}
