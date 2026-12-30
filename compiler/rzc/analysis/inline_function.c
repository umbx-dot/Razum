#include "analysis/inline_internal.h"

#include <stdio.h>
#include <string.h>

#include "common/arena.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

typedef struct {
    int stmts;
    int returns;
    bool unsafe_ctrl;
} CalleeMetrics;

static void measure_stmt(const Statement *stmt, CalleeMetrics *m, int loop_depth, int max_stmts) {
    if (stmt == NULL || m->unsafe_ctrl || m->stmts > max_stmts) {
        return;
    }
    m->stmts++;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) { measure_stmt(LIST_AT(stmt->block, Statement, i), m, loop_depth, max_stmts); }
            return;
        case STATEMENT_RETURN:
            m->returns++;
            if (loop_depth > 0) { m->unsafe_ctrl = true; }
            return;
        case STATEMENT_IF:
            measure_stmt(stmt->if_statement.then_branch, m, loop_depth, max_stmts);
            measure_stmt(stmt->if_statement.else_branch, m, loop_depth, max_stmts);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            measure_stmt(stmt->while_statement.body, m, loop_depth + 1, max_stmts);
            return;
        case STATEMENT_FOR:
            measure_stmt(stmt->for_statement.body, m, loop_depth + 1, max_stmts);
            return;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) { measure_stmt(LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, m, loop_depth + 1, max_stmts); }
            return;
        case STATEMENT_ASM:
        case STATEMENT_DEFER:
        case STATEMENT_GO:
        case STATEMENT_MULTI_BIND: m->unsafe_ctrl = true; return;
        default: return;
    }
}

static bool can_inline_callee(const Function *caller, const Function *callee, const IpaTable *ipa, int *budget, bool *needs_break) {
#ifdef RAZUM_NATIVE_FRONTEND
    uint32_t cflags = 0;
    if (callee == NULL || callee == caller || callee->body == NULL || callee->extern_dll != NULL ||
        callee->has_managed_values || callee->uses_new || callee->uses_free || callee->extra_returns > 0 ||
        callee->sret_shape != NULL || is_aggregate(callee->return_type) || owned_record(callee->return_shape)) {
        cflags |= 1u;
    }
    if (callee != NULL && ipa_is_recursive(ipa, callee)) {
        cflags |= 2u;
    }
    if (callee != NULL && callee->body != NULL && callee->body->kind == STATEMENT_BLOCK) {
        cflags |= 8u;
    }
    if ((cflags & 1u) == 0) {
        for (int i = 0; i < callee->parameters.count; i++) {
            const Parameter *p = LIST_AT(callee->parameters, Parameter, i);
            if (p->symbol == NULL || is_aggregate(p->type) || p->symbol->length_label != NULL || owns_storage(p->shape)) {
                cflags |= 1u;
                break;
            }
        }
    }
    if ((cflags & 1u) == 0) {
        for (int i = 0; i < callee->locals.count; i++) {
            const Symbol *l = LIST_AT(callee->locals, Symbol, i);
            if (l->length_label != NULL || owns_storage(l->shape)) {
                cflags |= 1u;
                break;
            }
        }
    }
    NativeInlineRequest ireq = {
        .budget = (int32_t)*budget,
        .caller_locals = (int32_t)caller->locals.count,
        .callee_locals = callee != NULL ? (int32_t)callee->locals.count : 0,
        .callee_params = callee != NULL ? (int32_t)callee->parameters.count : 0,
        .callee_priority = callee != NULL ? (int32_t)ipa_inline_priority(ipa, callee) : 0,
        .callee_flags = cflags | 32u,
    };
    if (rzc_analysis_inline_decide(&ireq) == 0) {
        return false;
    }
    CalleeMetrics m = {0};
    measure_stmt(callee->body, &m, 0, ireq.out_max_stmts);
    if (m.unsafe_ctrl) {
        cflags |= 4u;
    }
    bool tail_only = (cflags & 8u) != 0 &&
                     (m.returns == 0 || (m.returns == 1 && callee->body->block.count > 0 &&
                      LIST_AT(callee->body->block, Statement, callee->body->block.count - 1)->kind == STATEMENT_RETURN));
    if (tail_only) {
        cflags |= 16u;
    }
    ireq.callee_stmts = (int32_t)m.stmts;
    ireq.callee_returns = (int32_t)m.returns;
    ireq.callee_flags = cflags;
    if (rzc_analysis_inline_decide(&ireq) == 0) {
        return false;
    }
    *needs_break = ireq.out_needs_break != 0;
    *budget = (int)ireq.out_budget;
    return true;
#else
    if (callee == NULL || callee == caller || callee->body == NULL || callee->extern_dll != NULL ||
        callee->has_managed_values || callee->uses_new || callee->uses_free || callee->extra_returns > 0 ||
        callee->sret_shape != NULL || callee->parameters.count > 8 || is_aggregate(callee->return_type) || owned_record(callee->return_shape) ||
        ipa_is_recursive(ipa, callee) ||
        caller->locals.count + callee->locals.count + callee->parameters.count + 2 > 192) {
        return false;
    }
    for (int i = 0; i < callee->parameters.count; i++) {
        const Parameter *p = LIST_AT(callee->parameters, Parameter, i);
        if (p->symbol == NULL || is_aggregate(p->type) || p->symbol->length_label != NULL || owns_storage(p->shape)) { return false; }
    }
    for (int i = 0; i < callee->locals.count; i++) {
        const Symbol *l = LIST_AT(callee->locals, Symbol, i);
        if (l->length_label != NULL || owns_storage(l->shape)) { return false; }
    }
    int prio = ipa_inline_priority(ipa, callee);
    int max_stmts = prio >= 350 ? 48 : prio >= 200 ? 32 : 24;
    CalleeMetrics m = {0};
    measure_stmt(callee->body, &m, 0, max_stmts);
    if (m.unsafe_ctrl || m.stmts > max_stmts || callee->body->kind != STATEMENT_BLOCK) { return false; }
    bool tail_only = m.returns == 0 || (m.returns == 1 && callee->body->block.count > 0 &&
                     LIST_AT(callee->body->block, Statement, callee->body->block.count - 1)->kind == STATEMENT_RETURN);
    *needs_break = !tail_only;
    *budget -= 8;
    return true;
#endif
}

static Symbol *clone_local_symbol(Function *caller, const Symbol *orig, int inl_id, int slot) {
    Symbol *copy = arena_alloc(sizeof *copy);
    *copy = *orig;
    copy->kind = SYMBOL_LOCAL;
    copy->register_name = NULL;
    char lbuf[64];
    snprintf(lbuf, sizeof lbuf, ".@inl_%d_%d", inl_id, slot);
    copy->label = arena_copy_text(lbuf, strlen(lbuf));
    copy->name = copy->label;
    arena_list_push(&caller->locals, copy);
    return copy;
}

static Statement *build_inlined_block(Function *caller, const Function *callee, const Expression *call,
                                      Symbol *ret_sym, bool needs_break, int call_line, int call_col, int *id_counter) {
    int inl_id = ++(*id_counter);
    int total = callee->parameters.count + callee->locals.count;
    InlineSymMap *map = arena_alloc((size_t)(total > 0 ? total : 1) * sizeof *map);
    int count = 0;
    Statement *outer = new_statement(STATEMENT_BLOCK, call_line, call_col);
    for (int i = 0; i < callee->parameters.count; i++) {
        const Parameter *p = LIST_AT(callee->parameters, Parameter, i);
        Symbol *psym = clone_local_symbol(caller, p->symbol, inl_id, count);
        map[count++] = (InlineSymMap){.from = p->symbol, .to = psym};
        Statement *init = new_statement(STATEMENT_DECLARATION, call_line, call_col);
        init->declaration.name = psym->name;
        init->declaration.symbol = psym;
        init->declaration.type = psym->type;
        init->declaration.shape = (Shape *)psym->shape;
        init->declaration.initial = LIST_AT(call->call.arguments, Expression, i);
        arena_list_push(&outer->block, init);
    }
    for (int i = 0; i < callee->locals.count; i++) {
        const Symbol *l = LIST_AT(callee->locals, Symbol, i);
        Symbol *lsym = clone_local_symbol(caller, l, inl_id, count);
        map[count++] = (InlineSymMap){.from = l, .to = lsym};
    }
    if (ret_sym == NULL && callee->return_type != TYPE_VOID) {
        Symbol scratch = {.kind = SYMBOL_LOCAL, .type = callee->return_type, .shape = callee->return_shape,
                          .size = shape_size(callee->return_shape), .name = "ret"};
        ret_sym = clone_local_symbol(caller, &scratch, inl_id, count++);
    }
    InlineCloner cloner = {
        .caller = caller, .map = map, .map_count = count, .ret_sym = ret_sym,
        .ret_shape = callee->return_shape, .call_line = call_line, .call_col = call_col,
        .use_break = needs_break,
    };
    Statement *body_copy = inline_clone_stmt(&cloner, callee->body);
    if (needs_break) {
        Statement *wrap = new_statement(STATEMENT_DO, call_line, call_col);
        Expression *zero = new_expression(EXPRESSION_INT, call_line, call_col);
        zero->int_literal.value = 0;
        zero->type = TYPE_BOOL;
        wrap->while_statement.condition = zero;
        wrap->while_statement.body = body_copy;
        arena_list_push(&outer->block, wrap);
    } else {
        for (int i = 0; i < body_copy->block.count; i++) {
            arena_list_push(&outer->block, body_copy->block.items[i]);
        }
    }
    return outer;
}

static bool try_inline_call_stmt(Function *caller, Statement *stmt, const Expression *call,
                                 Symbol *ret_sym, const IpaTable *ipa, int *id_counter, int *budget) {
    bool needs_break = false;
    if (stmt->owner_drops != NULL || call == NULL || call->kind != EXPRESSION_CALL ||
        call->call.callee != NULL || call->call.target == NULL ||
        call->call.arguments.count != call->call.target->parameters.count) {
        return false;
    }
    if (ret_sym != NULL && (is_aggregate(ret_sym->type) || owns_storage(ret_sym->shape) ||
                            call->call.target->return_type != ret_sym->type)) {
        return false;
    }
    if (!can_inline_callee(caller, call->call.target, ipa, budget, &needs_break)) {
        return false;
    }
    int line = stmt->line > 0 ? stmt->line : caller->line;
    int col = stmt->column > 0 ? stmt->column : caller->column;
    *stmt = *build_inlined_block(caller, call->call.target, call, ret_sym, needs_break, line, col, id_counter);
    return true;
}

static void inline_in_stmt(Function *caller, Statement *stmt, const IpaTable *ipa, int *id_counter, int *budget) {
    if (stmt == NULL || *budget <= 0) { return; }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) { inline_in_stmt(caller, LIST_AT(stmt->block, Statement, i), ipa, id_counter, budget); }
            return;
        case STATEMENT_IF:
            inline_in_stmt(caller, stmt->if_statement.then_branch, ipa, id_counter, budget);
            inline_in_stmt(caller, stmt->if_statement.else_branch, ipa, id_counter, budget);
            return;
        case STATEMENT_WHILE:
        case STATEMENT_DO:
            inline_in_stmt(caller, stmt->while_statement.body, ipa, id_counter, budget);
            return;
        case STATEMENT_FOR:
            inline_in_stmt(caller, stmt->for_statement.body, ipa, id_counter, budget);
            return;
        case STATEMENT_SWITCH:
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                inline_in_stmt(caller, LIST_AT(stmt->switch_statement.cases, SwitchCase, i)->body, ipa, id_counter, budget);
            }
            return;
        case STATEMENT_CALL:
            try_inline_call_stmt(caller, stmt, stmt->call, NULL, ipa, id_counter, budget);
            return;
        case STATEMENT_DECLARATION:
            try_inline_call_stmt(caller, stmt, stmt->declaration.initial, stmt->declaration.symbol, ipa, id_counter, budget);
            return;
        case STATEMENT_ASSIGNMENT:
            if (stmt->assignment.operator == OP_ASSIGN && stmt->assignment.target != NULL &&
                stmt->assignment.target->kind == EXPRESSION_NAME && stmt->assignment.target->name.symbol != NULL &&
                stmt->assignment.target->name.symbol->kind != SYMBOL_GLOBAL) {
                try_inline_call_stmt(caller, stmt, stmt->assignment.value, stmt->assignment.target->name.symbol, ipa, id_counter, budget);
            }
            return;
        default:
            return;
    }
}

void inline_function_calls(Function *caller, const IpaTable *ipa, int *id_counter) {
    if (caller == NULL || caller->body == NULL || caller->extern_dll != NULL || contains_asm(caller->body)) {
        return;
    }
    int budget = 192;
    inline_in_stmt(caller, caller->body, ipa, id_counter, &budget);
}
