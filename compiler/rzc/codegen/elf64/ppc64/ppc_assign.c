#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_assign(PPCCtx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    if (op == OP_ASSIGN && ppc_is_slice(target->shape)) {
        ppc_emit_slice_value(ctx, rhs);
        ppc_push_a0(ctx);
        ppc_push_reg(ctx, PPC_A1);
        ppc_emit_addr(ctx, target);
        ppc_pop_reg(ctx, PPC_T0);
        ppc_pop_a1(ctx);
        ppc_std(ctx, PPC_A1, PPC_A0, 0);
        ppc_std(ctx, PPC_T0, PPC_A0, 8);
        return;
    }
    if (op == OP_ASSIGN && is_aggregate(target->type)) {
        int32_t sz = shape_size(target->shape);
        if (rhs->kind == EXPRESSION_CALL && ppc_is_sret(target->shape)) {
            int32_t tmp = ppc_alloc_sret_tmp(ctx, sz);
            ppc_emit_call_into(ctx, rhs, tmp, false);
            ppc_emit_addr(ctx, target);
            ppc_sub_fp(ctx, PPC_A1, tmp);
            ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, sz);
            return;
        }
        if (rhs->kind == EXPRESSION_LIST) {
            int32_t tmp = ppc_alloc_sret_tmp(ctx, sz);
            ppc_emit_init_agg(ctx, tmp, target->shape, rhs);
            ppc_emit_addr(ctx, target);
            ppc_sub_fp(ctx, PPC_A1, tmp);
            ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, sz);
            return;
        }
        ppc_emit_addr(ctx, target);
        ppc_push_a0(ctx);
        ppc_emit_addr(ctx, rhs);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, sz);
        return;
    }
    ppc_emit_addr(ctx, target);
    ppc_push_a0(ctx);
    if (op == OP_ASSIGN) {
        ppc_emit_expr(ctx, rhs);
        ppc_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        ppc_emit_binary(ctx, &fake);
    }
    ppc_pop_a1(ctx);
    ppc_store_a1(ctx, target->type);
}

void ppc_emit_switch(PPCCtx *ctx, const Statement *stmt) {
    const Expression *sel = stmt->switch_statement.value;
    ppc_emit_expr(ctx, sel);
    ppc_push_a0(ctx);
    int n = stmt->switch_statement.cases.count;
    int labels[256];
    int l_end = ppc_new_label(ctx);
    int l_default = l_end;
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        labels[i] = ppc_new_label(ctx);
        if (sc->is_default) {
            l_default = labels[i];
        }
        for (int j = 0; j < sc->values.count; j++) {
            const Expression *v = LIST_AT(sc->values, Expression, j);
            ppc_emit_expr(ctx, v);
            ppc_ld(ctx, PPC_T0, PPC_SP, 0);
            ppc_cmpd(ctx, PPC_T0, PPC_A0);
            ppc_bcond(ctx, 2, true, labels[i]);
        }
    }
    ppc_sp_free(ctx, 8);
    ppc_b(ctx, l_default);
    ctx->loops[ctx->loop_depth++] = (PPCLoop){l_end, -1};
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        ppc_bind_label(ctx, labels[i]);
        ppc_emit_stmt(ctx, sc->body);
        ppc_b(ctx, l_end);
    }
    ctx->loop_depth--;
    ppc_bind_label(ctx, l_end);
}
