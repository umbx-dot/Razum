#include "analysis/inline_internal.h"

#include "checking/checking.h"
#include "common/arena.h"

static bool expr_reads_sym(const Expression *e, const Symbol *sym) {
    if (e == NULL || sym == NULL) { return false; }
    switch (e->kind) {
        case EXPRESSION_NAME: return e->name.symbol == sym;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS: return expr_reads_sym(e->unary.operand, sym);
        case EXPRESSION_CAST: return expr_reads_sym(e->cast.operand, sym);
        case EXPRESSION_BINARY: return expr_reads_sym(e->binary.left, sym) || expr_reads_sym(e->binary.right, sym);
        case EXPRESSION_INDEX: return expr_reads_sym(e->index.base, sym) || expr_reads_sym(e->index.index, sym);
        case EXPRESSION_FIELD: return expr_reads_sym(e->field.base, sym);
        case EXPRESSION_CONDITIONAL:
            return expr_reads_sym(e->conditional.condition, sym) ||
                   expr_reads_sym(e->conditional.when_true, sym) ||
                   expr_reads_sym(e->conditional.when_false, sym);
        case EXPRESSION_NEW: return expr_reads_sym(e->allocation.count, sym);
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) {
                if (expr_reads_sym(LIST_AT(e->list, Expression, i), sym)) { return true; }
            }
            return false;
        case EXPRESSION_CALL:
            if (expr_reads_sym(e->call.callee, sym)) { return true; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                if (expr_reads_sym(LIST_AT(e->call.arguments, Expression, i), sym)) { return true; }
            }
            return false;
        default: return false;
    }
}

static bool stmt_reads_sym(const Statement *s, const Symbol *sym) {
    if (s == NULL || sym == NULL) { return false; }
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) {
                if (stmt_reads_sym(LIST_AT(s->block, Statement, i), sym)) { return true; }
            }
            return false;
        case STATEMENT_DECLARATION: return expr_reads_sym(s->declaration.initial, sym);
        case STATEMENT_ASSIGNMENT:
            if (s->assignment.target != NULL && s->assignment.target->kind == EXPRESSION_NAME &&
                s->assignment.target->name.symbol == sym && s->assignment.operator == OP_ASSIGN) {
                return expr_reads_sym(s->assignment.value, sym);
            }
            return expr_reads_sym(s->assignment.target, sym) || expr_reads_sym(s->assignment.value, sym);
        case STATEMENT_INCREMENT: return expr_reads_sym(s->increment.target, sym);
        case STATEMENT_IF:
            return expr_reads_sym(s->if_statement.condition, sym) ||
                   stmt_reads_sym(s->if_statement.then_branch, sym) ||
                   stmt_reads_sym(s->if_statement.else_branch, sym);
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            return expr_reads_sym(s->while_statement.condition, sym) ||
                   stmt_reads_sym(s->while_statement.body, sym);
        case STATEMENT_FOR:
            return stmt_reads_sym(s->for_statement.initial, sym) ||
                   expr_reads_sym(s->for_statement.condition, sym) ||
                   stmt_reads_sym(s->for_statement.step, sym) ||
                   stmt_reads_sym(s->for_statement.body, sym);
        case STATEMENT_SWITCH:
            if (expr_reads_sym(s->switch_statement.value, sym)) { return true; }
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                if (stmt_reads_sym(LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, sym)) { return true; }
            }
            return false;
        case STATEMENT_RETURN: return expr_reads_sym(s->return_value, sym);
        case STATEMENT_CALL: return expr_reads_sym(s->call, sym);
        case STATEMENT_MULTI_BIND: return expr_reads_sym(s->multi_bind.call, sym);
        case STATEMENT_DEFER: return stmt_reads_sym(s->defer_body, sym);
        case STATEMENT_GO:
        case STATEMENT_ASM: return true;
        default: return false;
    }
}

static void dse_block(const Function *fn, Statement *stmt, const IpaTable *ipa) {
    if (stmt == NULL || stmt->kind != STATEMENT_BLOCK) { return; }
    PointerList next_block = {0};
    for (int i = 0; i < stmt->block.count; i++) {
        Statement *cur = LIST_AT(stmt->block, Statement, i);
        if (cur == NULL) { continue; }
        if (cur->kind == STATEMENT_BLOCK) { dse_block(fn, cur, ipa); }
        else if (cur->kind == STATEMENT_IF) {
            dse_block(fn, cur->if_statement.then_branch, ipa);
            dse_block(fn, cur->if_statement.else_branch, ipa);
        } else if (cur->kind == STATEMENT_WHILE || cur->kind == STATEMENT_DO) {
            dse_block(fn, cur->while_statement.body, ipa);
        } else if (cur->kind == STATEMENT_FOR) {
            dse_block(fn, cur->for_statement.body, ipa);
            opt_hoist_for_invariants(cur, &next_block, ipa);
        } else if (cur->kind == STATEMENT_SWITCH) {
            for (int c = 0; c < cur->switch_statement.cases.count; c++) {
                dse_block(fn, LIST_AT(cur->switch_statement.cases, SwitchCase, c)->body, ipa);
            }
        }
        if (cur->owner_drops == NULL && cur->kind == STATEMENT_CALL && opt_expr_is_pure(cur->call, ipa)) { continue; }
        if (cur->owner_drops == NULL && cur->kind == STATEMENT_DECLARATION &&
            cur->declaration.symbol != NULL && cur->declaration.symbol->kind == SYMBOL_LOCAL &&
            !cur->declaration.symbol->address_taken && !owns_storage(cur->declaration.symbol->shape) &&
            opt_expr_is_pure(cur->declaration.initial, ipa) && !stmt_reads_sym(fn->body, cur->declaration.symbol)) {
            cur->declaration.symbol->is_dead = true;
            continue;
        }
        if (cur->owner_drops == NULL && cur->kind == STATEMENT_ASSIGNMENT &&
            cur->assignment.operator == OP_ASSIGN && cur->assignment.target != NULL &&
            cur->assignment.target->kind == EXPRESSION_NAME && cur->assignment.target->name.symbol != NULL &&
            cur->assignment.target->name.symbol->kind == SYMBOL_LOCAL &&
            !cur->assignment.target->name.symbol->address_taken &&
            !owns_storage(cur->assignment.target->name.symbol->shape) &&
            opt_expr_is_pure(cur->assignment.value, ipa)) {
            const Symbol *sym = cur->assignment.target->name.symbol;
            if (i + 1 < stmt->block.count) {
                const Statement *nxt = LIST_AT(stmt->block, Statement, i + 1);
                if (nxt != NULL && nxt->kind == STATEMENT_ASSIGNMENT && nxt->assignment.operator == OP_ASSIGN &&
                    nxt->assignment.target != NULL && nxt->assignment.target->kind == EXPRESSION_NAME &&
                    nxt->assignment.target->name.symbol == sym && !expr_reads_sym(nxt->assignment.value, sym)) {
                    continue;
                }
            }
        }
        arena_list_push(&next_block, cur);
        if (cur->kind == STATEMENT_RETURN || cur->kind == STATEMENT_BREAK || cur->kind == STATEMENT_CONTINUE) {
            break;
        }
    }
    stmt->block = next_block;
}

void opt_dse_and_licm(Function *function, const IpaTable *ipa) {
    if (function == NULL || function->body == NULL || function->extern_dll != NULL || contains_asm(function->body)) { return; }
    dse_block(function, function->body, ipa);
}
