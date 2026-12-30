#include "codegen/elf64/s390x/s390_internal.h"

static void emit_defers(S390Ctx *ctx) {
    if (ctx->defer_count <= 0) { return; }
    TextBuffer *c = &ctx->code;
    int saved = ctx->defer_count;
    ctx->defer_count = 0;
    s390_push_r2(c);
    s390_push_r(c, 3);
    s390_push_f0(c);
    for (int i = saved - 1; i >= 0; i--) {
        s390_emit_stmt(ctx, ctx->defers[i]);
    }
    s390_pop_f2(c);
    s390_be2(c, 0x2802u);
    s390_pop_r3(c);
    s390_pop_r2(c);
    ctx->defer_count = saved;
}

static void emit_switch(S390Ctx *ctx, const Statement *stmt) {
    TextBuffer *c = &ctx->code;
    const PointerList *cases = &stmt->switch_statement.cases;
    int l_end = s390_new_label(ctx);
    int l_default = l_end;
    int labels_buf[128];
    int n = cases->count < 128 ? cases->count : 128;
    s390_emit_expr(ctx, stmt->switch_statement.value);
    s390_push_r2(c);
    for (int i = 0; i < n; i++) {
        const SwitchCase *sc = LIST_AT(*cases, SwitchCase, i);
        labels_buf[i] = s390_new_label(ctx);
        if (sc->is_default) { l_default = labels_buf[i]; }
        for (int j = 0; j < sc->values.count; j++) {
            const Expression *val = LIST_AT(sc->values, Expression, j);
            s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
            s390_emit_expr(ctx, val);
            s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 0);
            s390_rre(c, 0xB920u, 3, 2);
            s390_brcl(ctx, 8, labels_buf[i]);
        }
    }
    s390_agfi(c, 15, 8);
    s390_brcl(ctx, 15, l_default);
    int cont = -1;
    for (int i = ctx->loop_depth - 1; i >= 0; i--) {
        if (ctx->loops[i].continue_label >= 0) { cont = ctx->loops[i].continue_label; break; }
    }
    for (int i = 0; i < n; i++) {
        s390_bind_label(ctx, labels_buf[i]);
        ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, cont};
        s390_emit_stmt(ctx, LIST_AT(*cases, SwitchCase, i)->body);
        ctx->loop_depth--;
        if (i + 1 < n) { s390_brcl(ctx, 15, l_end); }
    }
    s390_bind_label(ctx, l_end);
}

static void emit_return(S390Ctx *ctx, const Statement *stmt) {
    TextBuffer *c = &ctx->code;
    if (stmt->return_value != NULL && ctx->has_return_slot) {
        if (stmt->return_value->kind == EXPRESSION_CALL) {
            s390_emit_record_call(ctx, stmt->return_value, 2, -ctx->return_slot_off);
        } else {
            s390_load_frame_g(c, 2, -ctx->return_slot_off);
            s390_push_r2(c);
            s390_emit_addr(ctx, stmt->return_value);
            s390_rre(c, 0xB904u, 3, 2);
            s390_pop_r2(c);
            s390_emit_copy_bytes(ctx, shape_size(ctx->cur_fn->return_shape));
        }
    } else if (stmt->return_value != NULL && s390_is_slice(ctx->cur_fn->return_shape)) {
        s390_emit_slice_expr(ctx, stmt->return_value);
    } else if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
        s390_emit_expr(ctx, stmt->return_value);
        if (is_floating(ctx->cur_fn->return_type) && !is_floating(stmt->return_value->type)) {
            s390_rre(c, 0xB3A5u, 0, 2);
        }
    }
    emit_defers(ctx);
    s390_brcl(ctx, 15, ctx->epilogue_label);
}

void s390_emit_stmt(S390Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) { return; }
    TextBuffer *c = &ctx->code;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                s390_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: s390_emit_decl(ctx, stmt); return;
        case STATEMENT_ASSIGNMENT:
            s390_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = is_floating(stmt->increment.target->type) ? EXPRESSION_DOUBLE : EXPRESSION_INT,
                              .type = stmt->increment.target->type};
            if (is_floating(one.type)) { one.double_literal = 1.0; } else { one.int_literal.value = 1; }
            s390_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            return;
        }
        case STATEMENT_CALL: s390_emit_expr(ctx, stmt->call); return;
        case STATEMENT_MULTI_BIND:
            if (stmt->multi_bind.call != NULL) { s390_emit_expr(ctx, stmt->multi_bind.call); }
            return;
        case STATEMENT_GO:
            if (stmt->go_statement.call != NULL) { s390_emit_expr(ctx, stmt->go_statement.call); }
            return;
        case STATEMENT_DEFER:
            if (stmt->defer_body != NULL && ctx->defer_count < 32) {
                ctx->defers[ctx->defer_count++] = stmt->defer_body;
            }
            return;
        case STATEMENT_ASM: return;
        case STATEMENT_IF: {
            int l_else = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_emit_expr(ctx, stmt->if_statement.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 8, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            s390_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                s390_brcl(ctx, 15, l_end);
                s390_bind_label(ctx, l_else);
                s390_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_WHILE: {
            int l_cond = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_bind_label(ctx, l_cond);
            s390_emit_expr(ctx, stmt->while_statement.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 8, l_end);
            ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, l_cond};
            s390_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            s390_brcl(ctx, 15, l_cond);
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_DO: {
            int l_top = s390_new_label(ctx);
            int l_test = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_bind_label(ctx, l_top);
            ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, l_test};
            s390_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            s390_bind_label(ctx, l_test);
            s390_emit_expr(ctx, stmt->while_statement.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 7, l_top);
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) { s390_emit_stmt(ctx, stmt->for_statement.initial); }
            int l_cond = s390_new_label(ctx);
            int l_step = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                s390_emit_expr(ctx, stmt->for_statement.condition);
                s390_rre(c, 0xB902u, 2, 2);
                s390_brcl(ctx, 8, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, l_step};
            s390_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            s390_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) { s390_emit_stmt(ctx, stmt->for_statement.step); }
            s390_brcl(ctx, 15, l_cond);
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_SWITCH: emit_switch(ctx, stmt); return;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) { s390_brcl(ctx, 15, ctx->loops[ctx->loop_depth - 1].break_label); }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    s390_brcl(ctx, 15, ctx->loops[i].continue_label);
                    return;
                }
            }
            return;
        case STATEMENT_RETURN: emit_return(ctx, stmt); return;
    }
}
