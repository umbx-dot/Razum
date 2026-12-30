#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_assign(S64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    if (op == OP_ASSIGN && s64_is_slice(target->shape)) {
        s64_emit_slice_value(ctx, rhs);
        s64_push(ctx, S_O0);
        s64_push(ctx, S_O1);
        s64_emit_addr(ctx, target);
        s64_pop(ctx, S_G3);
        s64_pop(ctx, S_G2);
        s64_stx(ctx, S_G2, S_O0, 0);
        s64_stx(ctx, S_G3, S_O0, 8);
        return;
    }
    if (op == OP_ASSIGN && is_aggregate(target->type)) {
        int32_t sz = shape_size(target->shape);
        if (rhs->kind == EXPRESSION_CALL && s64_is_sret(target->shape)) {
            int32_t tmp = s64_alloc_sret_tmp(ctx, sz);
            s64_emit_call_into(ctx, rhs, tmp, false);
            s64_emit_addr(ctx, target);
            s64_sub_fp(ctx, S_O1, tmp);
            s64_emit_copy_bytes(ctx, S_O0, S_O1, sz);
            return;
        }
        if (rhs->kind == EXPRESSION_LIST) {
            int32_t tmp = s64_alloc_sret_tmp(ctx, sz);
            s64_emit_init_agg(ctx, tmp, target->shape, rhs);
            s64_emit_addr(ctx, target);
            s64_sub_fp(ctx, S_O1, tmp);
            s64_emit_copy_bytes(ctx, S_O0, S_O1, sz);
            return;
        }
        s64_emit_addr(ctx, target);
        s64_push(ctx, S_O0);
        s64_emit_addr(ctx, rhs);
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        s64_emit_copy_bytes(ctx, S_O0, S_O1, sz);
        return;
    }
    s64_emit_addr(ctx, target);
    s64_push(ctx, S_O0);
    if (op == OP_ASSIGN) {
        s64_emit_expr(ctx, rhs);
        s64_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        s64_emit_binary(ctx, &fake);
    }
    s64_pop(ctx, S_O1);
    s64_store_o1(ctx, target->type);
}

void s64_emit_switch(S64Ctx *ctx, const Statement *stmt) {
    const Expression *sel = stmt->switch_statement.value;
    s64_emit_expr(ctx, sel);
    s64_push(ctx, S_O0);
    int n = stmt->switch_statement.cases.count;
    int labels[256];
    int l_end = s64_new_label(ctx);
    int l_default = l_end;
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        labels[i] = s64_new_label(ctx);
        if (sc->is_default) { l_default = labels[i]; }
        for (int j = 0; j < sc->values.count; j++) {
            const Expression *v = LIST_AT(sc->values, Expression, j);
            s64_emit_expr(ctx, v);
            s64_ldx(ctx, S_G2, S_SP, S64_BIAS);
            s64_bcmp(ctx, 0x01u, S_G2, S_O0, labels[i]);
        }
    }
    s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
    s64_b(ctx, l_default);
    ctx->loops[ctx->loop_depth++] = (S64Loop){l_end, -1};
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        s64_bind_label(ctx, labels[i]);
        s64_emit_stmt(ctx, sc->body);
        s64_b(ctx, l_end);
    }
    ctx->loop_depth--;
    s64_bind_label(ctx, l_end);
}
