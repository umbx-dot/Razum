#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_copy_bytes(PPCCtx *ctx, uint8_t dst, uint8_t src, int32_t size) {
    if (size <= 0) {
        return;
    }
    if (size <= 64 && (size & 7) == 0) {
        for (int32_t off = 0; off < size; off += 8) {
            ppc_ld(ctx, PPC_T1, src, off);
            ppc_std(ctx, PPC_T1, dst, off);
        }
        return;
    }
    if (dst != PPC_A0 && src == PPC_A0) {
        ppc_mr(ctx, PPC_T1, src);
        ppc_mr(ctx, PPC_A0, dst);
        ppc_mr(ctx, PPC_A1, PPC_T1);
    } else {
        ppc_mr(ctx, PPC_A0, dst);
        ppc_mr(ctx, PPC_A1, src);
    }
    ppc_li64(ctx, PPC_A2, (uint64_t)size);
    ppc_bl(ctx, ctx->rt_memcpy);
}

void ppc_emit_zero_bytes(PPCCtx *ctx, uint8_t dst, int32_t size) {
    if (size <= 0) {
        return;
    }
    if (size <= 64 && (size & 7) == 0) {
        ppc_li64(ctx, PPC_T1, 0);
        for (int32_t off = 0; off < size; off += 8) {
            ppc_std(ctx, PPC_T1, dst, off);
        }
        return;
    }
    ppc_mr(ctx, PPC_A0, dst);
    ppc_li64(ctx, PPC_A1, 0);
    ppc_li64(ctx, PPC_A2, (uint64_t)size);
    ppc_bl(ctx, ctx->rt_memset);
}

void ppc_emit_slice_value(PPCCtx *ctx, const Expression *expr) {
    if (expr == NULL || (expr->type == TYPE_POINTER && expr->shape == NULL)) {
        ppc_li64(ctx, PPC_A0, 0);
        ppc_li64(ctx, PPC_A1, 0);
        return;
    }
    const Shape *s = expr->shape;
    if (expr->kind == EXPRESSION_STRING) {
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, expr->string.bytes, expr->string.length));
        ppc_li64(ctx, PPC_A1, (uint64_t)expr->string.length);
        return;
    }
    if (expr->kind == EXPRESSION_NEW || expr->kind == EXPRESSION_LIST) {
        ppc_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice || expr->call.shrinks_array) { ppc_emit_slice_call(ctx, expr); }
        else if (expr->call.is_append) { ppc_emit_append_call(ctx, expr); }
        else { ppc_emit_call(ctx, expr); }
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int l_false = ppc_new_label(ctx);
        int l_end = ppc_new_label(ctx);
        ppc_emit_expr(ctx, expr->conditional.condition);
        ppc_bcond_zero(ctx, true, l_false);
        ppc_emit_slice_value(ctx, expr->conditional.when_true);
        ppc_b(ctx, l_end);
        ppc_bind_label(ctx, l_false);
        ppc_emit_slice_value(ctx, expr->conditional.when_false);
        ppc_bind_label(ctx, l_end);
        return;
    }
    if (s != NULL && s->kind == TYPE_ARRAY && s->count >= 0) {
        ppc_emit_addr(ctx, expr);
        ppc_li64(ctx, PPC_A1, (uint64_t)s->count);
        return;
    }
    if (expr->type == TYPE_STRING) {
        ppc_emit_expr(ctx, expr);
        ppc_push_a0(ctx);
        ppc_bl(ctx, ctx->rt_strlen);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        return;
    }
    ppc_emit_addr(ctx, expr);
    ppc_ld(ctx, PPC_A1, PPC_A0, 8);
    ppc_ld(ctx, PPC_A0, PPC_A0, 0);
}

void ppc_emit_owner_drops(PPCCtx *ctx, const OwnerDrop *drops) {
    (void)ctx;
    (void)drops;
}
