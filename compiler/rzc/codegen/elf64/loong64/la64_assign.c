#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_assign(LA64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    if (op == OP_ASSIGN && la64_is_slice(target->shape)) {
        la64_emit_slice_value(ctx, rhs);
        la64_push_a0(c);
        la64_push_reg(c, 5);
        la64_emit_addr(ctx, target);
        la64_pop_reg(c, 13);
        la64_pop_a1(c);
        la64_b4(c, 0x29C00085u);
        la64_b4(c, 0x29C0208Du);
        return;
    }
    if (op == OP_ASSIGN && is_aggregate(target->type)) {
        int32_t sz = shape_size(target->shape);
        if (rhs->kind == EXPRESSION_CALL && la64_is_sret(target->shape)) {
            int32_t tmp = la64_alloc_sret_tmp(ctx, sz);
            la64_emit_call_into(ctx, rhs, tmp, false);
            la64_emit_addr(ctx, target);
            la64_sub_fp(c, 5, tmp);
            la64_emit_copy_bytes(ctx, 4, 5, sz);
            return;
        }
        if (rhs->kind == EXPRESSION_LIST) {
            int32_t tmp = la64_alloc_sret_tmp(ctx, sz);
            la64_emit_init_agg(ctx, tmp, target->shape, rhs);
            la64_emit_addr(ctx, target);
            la64_sub_fp(c, 5, tmp);
            la64_emit_copy_bytes(ctx, 4, 5, sz);
            return;
        }
        la64_emit_addr(ctx, target);
        la64_push_a0(c);
        la64_emit_addr(ctx, rhs);
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        la64_emit_copy_bytes(ctx, 4, 5, sz);
        return;
    }
    la64_emit_addr(ctx, target);
    la64_push_a0(c);
    if (op == OP_ASSIGN) {
        la64_emit_expr(ctx, rhs);
        la64_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        la64_emit_binary(ctx, &fake);
    }
    la64_pop_a1(c);
    la64_store_a1(c, target->type);
}

void la64_emit_switch(LA64Ctx *ctx, const Statement *stmt) {
    TextBuffer *c = &ctx->code;
    const Expression *sel = stmt->switch_statement.value;
    la64_emit_expr(ctx, sel);
    la64_push_a0(c);
    int n = stmt->switch_statement.cases.count;
    int labels[256];
    int l_end = la64_new_label(ctx);
    int l_default = l_end;
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        labels[i] = la64_new_label(ctx);
        if (sc->is_default) {
            l_default = labels[i];
        }
        for (int j = 0; j < sc->values.count; j++) {
            const Expression *v = LIST_AT(sc->values, Expression, j);
            la64_b4(c, 0x28C0006Du);
            la64_emit_expr(ctx, v);
            la64_b4(c, 0x5C0009A4u);
            la64_b(ctx, labels[i]);
        }
    }
    la64_b4(c, 0x02C04063u);
    la64_b(ctx, l_default);
    ctx->loops[ctx->loop_depth++] = (LA64Loop){l_end, -1};
    for (int i = 0; i < n && i < 256; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        la64_bind_label(ctx, labels[i]);
        la64_emit_stmt(ctx, sc->body);
        la64_b(ctx, l_end);
    }
    ctx->loop_depth--;
    la64_bind_label(ctx, l_end);
}
