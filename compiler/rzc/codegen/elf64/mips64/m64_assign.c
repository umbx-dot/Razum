#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_assign(M64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    if (op == OP_ASSIGN && m64_is_slice(target->shape)) {
        m64_emit_slice_value(ctx, rhs);
        m64_push(ctx, M_V0);
        m64_push(ctx, M_V1);
        m64_emit_addr(ctx, target);
        m64_pop(ctx, M_T1);
        m64_pop(ctx, M_T0);
        m64_sd(ctx, M_T0, M_V0, 0);
        m64_sd(ctx, M_T1, M_V0, 8);
        return;
    }
    if (op == OP_ASSIGN && is_aggregate(target->type)) {
        int32_t sz = shape_size(target->shape);
        if (rhs->kind == EXPRESSION_CALL && m64_is_sret(target->shape)) {
            int32_t tmp = m64_alloc_sret_tmp(ctx, sz);
            m64_emit_call_into(ctx, rhs, tmp, false);
            m64_emit_addr(ctx, target);
            m64_sub_fp(ctx, M_A1, tmp);
            m64_emit_copy_bytes(ctx, M_V0, M_A1, sz);
            return;
        }
        if (rhs->kind == EXPRESSION_LIST) {
            int32_t tmp = m64_alloc_sret_tmp(ctx, sz);
            m64_emit_init_agg(ctx, tmp, target->shape, rhs);
            m64_emit_addr(ctx, target);
            m64_sub_fp(ctx, M_A1, tmp);
            m64_emit_copy_bytes(ctx, M_V0, M_A1, sz);
            return;
        }
        m64_emit_addr(ctx, target);
        m64_push(ctx, M_V0);
        m64_emit_addr(ctx, rhs);
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_A0);
        m64_emit_copy_bytes(ctx, M_A0, M_A1, sz);
        return;
    }
    m64_emit_addr(ctx, target);
    m64_push(ctx, M_V0);
    if (op == OP_ASSIGN) {
        m64_emit_expr(ctx, rhs);
        m64_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        m64_emit_binary(ctx, &fake);
    }
    m64_pop(ctx, M_A1);
    m64_store_a1(ctx, target->type);
}

void m64_emit_switch(M64Ctx *ctx, const Statement *stmt) {
    const Expression *sel = stmt->switch_statement.value;
    m64_emit_expr(ctx, sel);
    m64_push(ctx, M_V0);
    int n = stmt->switch_statement.cases.count;
    int labels[256];
    int l_end = m64_new_label(ctx);
    int l_default = l_end;
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        labels[i] = m64_new_label(ctx);
        if (sc->is_default) { l_default = labels[i]; }
        for (int j = 0; j < sc->values.count; j++) {
            const Expression *v = LIST_AT(sc->values, Expression, j);
            m64_ld(ctx, M_T0, M_SP, 0);
            m64_emit_expr(ctx, v);
            m64_ld(ctx, M_T0, M_SP, 0);
            m64_bcmp(ctx, 0x04u, M_T0, M_V0, labels[i]);
        }
    }
    m64_daddiu(ctx, M_SP, M_SP, 16);
    m64_b(ctx, l_default);
    ctx->loops[ctx->loop_depth++] = (M64Loop){l_end, -1};
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        m64_bind_label(ctx, labels[i]);
        m64_emit_stmt(ctx, sc->body);
        m64_b(ctx, l_end);
    }
    ctx->loop_depth--;
    m64_bind_label(ctx, l_end);
}
