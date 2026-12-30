#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_copy_bytes(LA64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size) {
    if (size <= 0) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            uint32_t imm = (uint32_t)(off & 0xFFFu);
            la64_b4(c, 0x28C00000u | (imm << 10) | ((uint32_t)src << 5) | 12u);
            la64_b4(c, 0x29C00000u | (imm << 10) | ((uint32_t)dst << 5) | 12u);
        }
        return;
    }
    if (dst != 4) {
        la64_b4(c, 0x00150004u | ((uint32_t)dst << 5));
    }
    if (src != 5) {
        if (src == 4 && dst != 4) {
            la64_b4(c, 0x00150085u);
        } else {
            la64_b4(c, 0x00150005u | ((uint32_t)src << 5));
        }
    }
    la64_li64(c, 6, (uint64_t)size);
    la64_bl(ctx, ctx->rt_memcpy);
}

void la64_emit_zero_bytes(LA64Ctx *ctx, uint8_t dst, int32_t size) {
    if (size <= 0) {
        return;
    }
    TextBuffer *c = &ctx->code;
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            uint32_t imm = (uint32_t)(off & 0xFFFu);
            la64_b4(c, 0x29C00000u | (imm << 10) | ((uint32_t)dst << 5));
        }
        return;
    }
    if (dst != 4) {
        la64_b4(c, 0x00150004u | ((uint32_t)dst << 5));
    }
    la64_li64(c, 5, 0);
    la64_li64(c, 6, (uint64_t)size);
    la64_bl(ctx, ctx->rt_memset);
}

void la64_emit_slice_value(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr == NULL || (expr->type == TYPE_POINTER && expr->shape == NULL)) {
        la64_li64(c, 4, 0);
        la64_li64(c, 5, 0);
        return;
    }
    const Shape *s = expr->shape;
    if (expr->kind == EXPRESSION_STRING) {
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, expr->string.bytes, expr->string.length));
        la64_li64(c, 5, (uint64_t)expr->string.length);
        return;
    }
    if (expr->kind == EXPRESSION_NEW || expr->kind == EXPRESSION_LIST) {
        la64_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice || expr->call.shrinks_array) { la64_emit_slice_call(ctx, expr); }
        else if (expr->call.is_append) { la64_emit_append_call(ctx, expr); }
        else { la64_emit_call(ctx, expr); }
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = la64_new_label(ctx);
        int l_end = la64_new_label(ctx);
        la64_emit_expr(ctx, expr->conditional.condition);
        la64_bcond_zero(ctx, true, l_false);
        la64_emit_slice_value(ctx, expr->conditional.when_true);
        la64_b(ctx, l_end);
        la64_bind_label(ctx, l_false);
        la64_emit_slice_value(ctx, expr->conditional.when_false);
        la64_bind_label(ctx, l_end);
        return;
    }
    if (s != NULL && s->kind == TYPE_ARRAY && s->count >= 0) {
        la64_emit_addr(ctx, expr);
        la64_li64(c, 5, (uint64_t)s->count);
        return;
    }
    if (expr->type == TYPE_STRING) {
        la64_emit_expr(ctx, expr);
        la64_push_a0(c);
        la64_bl(ctx, ctx->rt_strlen);
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        return;
    }
    la64_emit_addr(ctx, expr);
    la64_b4(c, 0x28C02085u);
    la64_b4(c, 0x28C00084u);
}

void la64_emit_owner_drops(LA64Ctx *ctx, const OwnerDrop *drops) {
    (void)ctx;
    (void)drops;
}
