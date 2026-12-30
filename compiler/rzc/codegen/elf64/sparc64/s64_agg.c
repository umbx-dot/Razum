#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_copy_bytes(S64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size) {
    if (size <= 0) { return; }
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            s64_ldx(ctx, S_G2, src, off);
            s64_stx(ctx, S_G2, dst, off);
        }
        return;
    }
    if (dst == S_O1 && src == S_O0) {
        s64_mov(ctx, S_G2, src);
        s64_mov(ctx, S_O0, dst);
        s64_mov(ctx, S_O1, S_G2);
    } else {
        s64_mov(ctx, S_O0, dst);
        s64_mov(ctx, S_O1, src);
    }
    s64_li64(ctx, S_O2, (uint64_t)size);
    s64_call(ctx, ctx->rt_memcpy);
}

void s64_emit_zero_bytes(S64Ctx *ctx, uint8_t dst, int32_t size) {
    if (size <= 0) { return; }
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            s64_stx(ctx, S_G0, dst, off);
        }
        return;
    }
    s64_mov(ctx, S_O0, dst);
    s64_li64(ctx, S_O1, 0);
    s64_li64(ctx, S_O2, (uint64_t)size);
    s64_call(ctx, ctx->rt_memset);
}

void s64_emit_slice_value(S64Ctx *ctx, const Expression *expr) {
    if (expr == NULL || (expr->type == TYPE_POINTER && expr->shape == NULL)) {
        s64_li64(ctx, S_O0, 0);
        s64_li64(ctx, S_O1, 0);
        return;
    }
    const Shape *s = expr->shape;
    if (expr->kind == EXPRESSION_STRING) {
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, expr->string.bytes, expr->string.length));
        s64_li64(ctx, S_O1, (uint64_t)expr->string.length);
        return;
    }
    if (expr->kind == EXPRESSION_NEW || expr->kind == EXPRESSION_LIST) {
        s64_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice || expr->call.shrinks_array) { s64_emit_slice_call(ctx, expr); }
        else if (expr->call.is_append) { s64_emit_append_call(ctx, expr); }
        else { s64_emit_call(ctx, expr); }
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = s64_new_label(ctx), l_end = s64_new_label(ctx);
        s64_emit_expr(ctx, expr->conditional.condition);
        s64_bcond_zero(ctx, true, l_false);
        s64_emit_slice_value(ctx, expr->conditional.when_true);
        s64_b(ctx, l_end);
        s64_bind_label(ctx, l_false);
        s64_emit_slice_value(ctx, expr->conditional.when_false);
        s64_bind_label(ctx, l_end);
        return;
    }
    if (s != NULL && s->kind == TYPE_ARRAY && s->count >= 0) {
        s64_emit_addr(ctx, expr);
        s64_li64(ctx, S_O1, (uint64_t)s->count);
        return;
    }
    if (expr->type == TYPE_STRING) {
        s64_emit_expr(ctx, expr);
        s64_push(ctx, S_O0);
        s64_call(ctx, ctx->rt_strlen);
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        return;
    }
    s64_emit_addr(ctx, expr);
    s64_ldx(ctx, S_O1, S_O0, 8);
    s64_ldx(ctx, S_O0, S_O0, 0);
}

void s64_emit_owner_drops(S64Ctx *ctx, const OwnerDrop *drops) {
    (void)ctx;
    (void)drops;
}
