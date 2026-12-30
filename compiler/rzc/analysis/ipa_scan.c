#include "analysis/inline_internal.h"

#include <string.h>

#include "checking/checking.h"
#include "common/arena.h"

int ipa_find(const IpaTable *ipa, const Function *fn) {
    if (ipa == NULL || fn == NULL) { return -1; }
    for (int i = 0; i < ipa->count; i++) {
        if (ipa->funcs[i] == fn) { return i; }
    }
    return -1;
}

static void add_edge(IpaBuilder *b, int u, int v, uint64_t pmap, int loop_depth) {
    if (u < 0 || v < 0) { return; }
    b->call_counts[v]++;
    if (loop_depth > 0) { b->loop_calls[v]++; }
    for (int i = 0; i < b->edge_count; i++) {
        if (b->edge_from[i] == u && b->edge_to[i] == v && b->edge_pmap[i] == pmap) { return; }
    }
    if (b->edge_count >= b->edge_cap) {
        int next = b->edge_cap == 0 ? 256 : b->edge_cap * 2;
        int32_t *nf = arena_alloc((size_t)next * sizeof *nf);
        int32_t *nt = arena_alloc((size_t)next * sizeof *nt);
        uint64_t *nm = arena_alloc((size_t)next * sizeof *nm);
        if (b->edge_count > 0) {
            memcpy(nf, b->edge_from, (size_t)b->edge_count * sizeof *nf);
            memcpy(nt, b->edge_to, (size_t)b->edge_count * sizeof *nt);
            memcpy(nm, b->edge_pmap, (size_t)b->edge_count * sizeof *nm);
        }
        b->edge_from = nf;
        b->edge_to = nt;
        b->edge_pmap = nm;
        b->edge_cap = next;
    }
    int idx = b->edge_count++;
    b->edge_from[idx] = u;
    b->edge_to[idx] = v;
    b->edge_pmap[idx] = pmap;
}

static void mark_param_esc(IpaBuilder *b, int fn_idx, const Expression *e) {
    if (e == NULL) { return; }
    if (e->kind == EXPRESSION_NAME && e->name.symbol != NULL && e->name.symbol->kind == SYMBOL_PARAMETER) {
        int p = e->name.symbol->index;
        if (p >= 0 && p < 8) { b->ipa->param_esc[fn_idx] |= (1u << p); }
    }
}

static void scan_expr(IpaBuilder *b, int fn_idx, const Expression *e, int loop_depth, bool escapes) {
    if (e == NULL) { return; }
    switch (e->kind) {
        case EXPRESSION_NAME:
            if (e->name.symbol != NULL && e->name.symbol->kind == SYMBOL_GLOBAL) {
                b->ipa->flags[fn_idx] |= IPA_READS_GLOBAL;
            }
            if (escapes || e->name.moves_owner) { mark_param_esc(b, fn_idx, e); }
            return;
        case EXPRESSION_ADDRESS:
            b->ipa->flags[fn_idx] |= IPA_IMPURE;
            mark_param_esc(b, fn_idx, e->unary.operand);
            scan_expr(b, fn_idx, e->unary.operand, loop_depth, true);
            return;
        case EXPRESSION_DEREF:
        case EXPRESSION_UNARY:
            scan_expr(b, fn_idx, e->unary.operand, loop_depth, false);
            return;
        case EXPRESSION_CAST:
            scan_expr(b, fn_idx, e->cast.operand, loop_depth, escapes);
            return;
        case EXPRESSION_BINARY:
            scan_expr(b, fn_idx, e->binary.left, loop_depth, false);
            scan_expr(b, fn_idx, e->binary.right, loop_depth, false);
            return;
        case EXPRESSION_INDEX:
            scan_expr(b, fn_idx, e->index.base, loop_depth, false);
            scan_expr(b, fn_idx, e->index.index, loop_depth, false);
            return;
        case EXPRESSION_FIELD:
            scan_expr(b, fn_idx, e->field.base, loop_depth, false);
            return;
        case EXPRESSION_CONDITIONAL:
            scan_expr(b, fn_idx, e->conditional.condition, loop_depth, false);
            scan_expr(b, fn_idx, e->conditional.when_true, loop_depth, escapes);
            scan_expr(b, fn_idx, e->conditional.when_false, loop_depth, escapes);
            return;
        case EXPRESSION_NEW:
            b->ipa->flags[fn_idx] |= IPA_ALLOCATES;
            scan_expr(b, fn_idx, e->allocation.count, loop_depth, false);
            return;
        case EXPRESSION_LIST:
            for (int i = 0; i < e->list.count; i++) {
                scan_expr(b, fn_idx, LIST_AT(e->list, Expression, i), loop_depth, true);
            }
            return;
        case EXPRESSION_CALL: {
            if (e->call.callee != NULL || e->call.target == NULL) {
                b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_WRITES_GLOBAL | IPA_HAS_INDIRECT;
                scan_expr(b, fn_idx, e->call.callee, loop_depth, false);
                for (int i = 0; i < e->call.arguments.count; i++) {
                    scan_expr(b, fn_idx, LIST_AT(e->call.arguments, Expression, i), loop_depth, true);
                }
                return;
            }
            int target_idx = ipa_find(b->ipa, e->call.target);
            uint64_t pmap = 0;
            bool special = e->call.is_free || e->call.shrinks_array || e->call.is_slice || e->call.is_append;
            if (special) { b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_ALLOCATES; }
            for (int i = 0; i < e->call.arguments.count; i++) {
                const Expression *arg = LIST_AT(e->call.arguments, Expression, i);
                if (!special && target_idx >= 0 && arg != NULL && arg->kind == EXPRESSION_NAME &&
                    arg->name.symbol != NULL && arg->name.symbol->kind == SYMBOL_PARAMETER &&
                    arg->name.symbol->index >= 0 && arg->name.symbol->index < 8 && i < 8) {
                    int p = arg->name.symbol->index;
                    uint64_t shift = (uint64_t)(p * 4);
                    if (((pmap >> shift) & 15u) == 0) { pmap |= ((uint64_t)(i + 1) << shift); }
                    else { b->ipa->param_esc[fn_idx] |= (1u << p); }
                } else {
                    scan_expr(b, fn_idx, arg, loop_depth, special || target_idx < 0);
                }
            }
            if (target_idx >= 0) { add_edge(b, fn_idx, target_idx, pmap, loop_depth); }
            else { b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_WRITES_GLOBAL; }
            return;
        }
        default: return;
    }
}

static void mark_write_target(IpaBuilder *b, int fn_idx, const Expression *t) {
    if (t == NULL) { return; }
    if (t->kind == EXPRESSION_NAME && t->name.symbol != NULL) {
        if (t->name.symbol->kind == SYMBOL_GLOBAL) { b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_WRITES_GLOBAL; }
        else if (t->name.symbol->is_reference) { b->ipa->flags[fn_idx] |= IPA_IMPURE; }
    } else if (t->kind != EXPRESSION_NAME) {
        b->ipa->flags[fn_idx] |= IPA_IMPURE;
    }
}

void ipa_scan_stmt(IpaBuilder *b, int fn_idx, const Statement *s, int loop_depth) {
    if (s == NULL) { return; }
    b->ipa->stmts[fn_idx]++;
    switch (s->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < s->block.count; i++) { ipa_scan_stmt(b, fn_idx, LIST_AT(s->block, Statement, i), loop_depth); }
            return;
        case STATEMENT_DECLARATION:
            scan_expr(b, fn_idx, s->declaration.initial, loop_depth, true);
            return;
        case STATEMENT_ASSIGNMENT:
            mark_write_target(b, fn_idx, s->assignment.target);
            scan_expr(b, fn_idx, s->assignment.target, loop_depth, false);
            scan_expr(b, fn_idx, s->assignment.value, loop_depth, true);
            return;
        case STATEMENT_INCREMENT:
            mark_write_target(b, fn_idx, s->increment.target);
            scan_expr(b, fn_idx, s->increment.target, loop_depth, false);
            return;
        case STATEMENT_IF:
            scan_expr(b, fn_idx, s->if_statement.condition, loop_depth, false);
            ipa_scan_stmt(b, fn_idx, s->if_statement.then_branch, loop_depth);
            ipa_scan_stmt(b, fn_idx, s->if_statement.else_branch, loop_depth);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            scan_expr(b, fn_idx, s->while_statement.condition, loop_depth + 1, false);
            ipa_scan_stmt(b, fn_idx, s->while_statement.body, loop_depth + 1);
            return;
        case STATEMENT_FOR:
            ipa_scan_stmt(b, fn_idx, s->for_statement.initial, loop_depth);
            scan_expr(b, fn_idx, s->for_statement.condition, loop_depth + 1, false);
            ipa_scan_stmt(b, fn_idx, s->for_statement.body, loop_depth + 1);
            ipa_scan_stmt(b, fn_idx, s->for_statement.step, loop_depth + 1);
            return;
        case STATEMENT_SWITCH:
            scan_expr(b, fn_idx, s->switch_statement.value, loop_depth, false);
            for (int i = 0; i < s->switch_statement.cases.count; i++) {
                ipa_scan_stmt(b, fn_idx, LIST_AT(s->switch_statement.cases, SwitchCase, i)->body, loop_depth);
            }
            return;
        case STATEMENT_RETURN: scan_expr(b, fn_idx, s->return_value, loop_depth, true); return;
        case STATEMENT_CALL: scan_expr(b, fn_idx, s->call, loop_depth, false); return;
        case STATEMENT_MULTI_BIND: scan_expr(b, fn_idx, s->multi_bind.call, loop_depth, true); return;
        case STATEMENT_ASM: b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_WRITES_GLOBAL | IPA_HAS_ASM; return;
        case STATEMENT_GO:
            b->ipa->flags[fn_idx] |= IPA_IMPURE | IPA_WRITES_GLOBAL;
            b->ipa->param_esc[fn_idx] = 255u;
            return;
        case STATEMENT_DEFER:
            b->ipa->flags[fn_idx] |= IPA_IMPURE;
            ipa_scan_stmt(b, fn_idx, s->defer_body, loop_depth);
            return;
        default: return;
    }
}
