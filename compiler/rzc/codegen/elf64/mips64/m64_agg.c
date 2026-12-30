#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_copy_bytes(M64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size) {
    if (size <= 0) { return; }
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            m64_ld(ctx, M_T0, src, (int16_t)off);
            m64_sd(ctx, M_T0, dst, (int16_t)off);
        }
        return;
    }
    if (dst == M_A1 && src == M_A0) {
        m64_mov(ctx, M_T0, src);
        m64_mov(ctx, M_A0, dst);
        m64_mov(ctx, M_A1, M_T0);
    } else {
        m64_mov(ctx, M_A0, dst);
        m64_mov(ctx, M_A1, src);
    }
    m64_li64(ctx, M_A2, (uint64_t)size);
    m64_jal(ctx, ctx->rt_memcpy);
}

void m64_emit_zero_bytes(M64Ctx *ctx, uint8_t dst, int32_t size) {
    if (size <= 0) { return; }
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            m64_sd(ctx, M_ZERO, dst, (int16_t)off);
        }
        return;
    }
    m64_mov(ctx, M_A0, dst);
    m64_li64(ctx, M_A1, 0);
    m64_li64(ctx, M_A2, (uint64_t)size);
    m64_jal(ctx, ctx->rt_memset);
}

void m64_emit_slice_value(M64Ctx *ctx, const Expression *expr) {
    if (expr == NULL || (expr->type == TYPE_POINTER && expr->shape == NULL)) {
        m64_li64(ctx, M_V0, 0);
        m64_li64(ctx, M_V1, 0);
        return;
    }
    const Shape *s = expr->shape;
    if (expr->kind == EXPRESSION_STRING) {
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, expr->string.bytes, expr->string.length));
        m64_li64(ctx, M_V1, (uint64_t)expr->string.length);
        return;
    }
    if (expr->kind == EXPRESSION_NEW || expr->kind == EXPRESSION_LIST) {
        m64_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice || expr->call.shrinks_array) { m64_emit_slice_call(ctx, expr); }
        else if (expr->call.is_append) { m64_emit_append_call(ctx, expr); }
        else { m64_emit_call(ctx, expr); }
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = m64_new_label(ctx);
        int l_end = m64_new_label(ctx);
        m64_emit_expr(ctx, expr->conditional.condition);
        m64_bcond_zero(ctx, true, l_false);
        m64_emit_slice_value(ctx, expr->conditional.when_true);
        m64_b(ctx, l_end);
        m64_bind_label(ctx, l_false);
        m64_emit_slice_value(ctx, expr->conditional.when_false);
        m64_bind_label(ctx, l_end);
        return;
    }
    if (s != NULL && s->kind == TYPE_ARRAY && s->count >= 0) {
        m64_emit_addr(ctx, expr);
        m64_li64(ctx, M_V1, (uint64_t)s->count);
        return;
    }
    if (expr->type == TYPE_STRING) {
        m64_emit_expr(ctx, expr);
        m64_push(ctx, M_V0);
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_strlen);
        m64_mov(ctx, M_V1, M_V0);
        m64_pop(ctx, M_V0);
        return;
    }
    m64_emit_addr(ctx, expr);
    m64_ld(ctx, M_V1, M_V0, 8);
    m64_ld(ctx, M_V0, M_V0, 0);
}

void m64_emit_owner_drops(M64Ctx *ctx, const OwnerDrop *drops) {
    (void)ctx;
    (void)drops;
}
