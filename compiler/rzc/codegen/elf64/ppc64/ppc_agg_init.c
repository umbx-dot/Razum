#include "codegen/elf64/ppc64/ppc_internal.h"

static void ppc_store_elem_ptr(PPCCtx *ctx, const Shape *elem, const Expression *item, uint8_t base_reg, int32_t byte_off) {
    if (is_aggregate(elem->kind)) {
        ppc_addi(ctx, PPC_A0, base_reg, byte_off);
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, item);
        ppc_pop_a1(ctx);
        ppc_emit_copy_bytes(ctx, PPC_A1, PPC_A0, shape_size(elem));
        return;
    }
    ppc_push_reg(ctx, base_reg);
    ppc_emit_expr(ctx, item);
    ppc_emit_cast(ctx, item->type, elem->kind);
    ppc_pop_a1(ctx);
    if (byte_off != 0) {
        ppc_addi(ctx, PPC_A1, PPC_A1, byte_off);
    }
    ppc_store_a1(ctx, elem->kind);
}

void ppc_emit_list_expr(PPCCtx *ctx, const Expression *expr) {
    const Shape *shape = expr->shape;
    int32_t count = expr->list.count;
    if (ppc_is_slice(shape)) {
        int32_t esize = shape_size(shape->element);
        int32_t bytes = count * esize;
        ppc_li64(ctx, PPC_A0, (uint64_t)(bytes > 0 ? bytes : 1));
        ppc_bl(ctx, ctx->rt_alloc);
        ppc_push_a0(ctx);
        for (int i = 0; i < count; i++) {
            const Expression *item = LIST_AT(expr->list, Expression, i);
            ppc_ld(ctx, PPC_T0, PPC_SP, 0);
            ppc_store_elem_ptr(ctx, shape->element, item, PPC_T0, i * esize);
        }
        ppc_pop_a0(ctx);
        ppc_li64(ctx, PPC_A1, (uint64_t)count);
        return;
    }
    int32_t total = shape_size(shape);
    int32_t tmp = ppc_alloc_sret_tmp(ctx, total > 0 ? total : 8);
    ppc_emit_init_agg(ctx, tmp, shape, expr);
    ppc_sub_fp(ctx, PPC_A0, tmp);
}

void ppc_emit_init_agg(PPCCtx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    int32_t sz = shape_size(shape);
    ppc_sub_fp(ctx, PPC_A0, base_off);
    ppc_emit_zero_bytes(ctx, PPC_A0, sz);
    if (init == NULL) {
        return;
    }
    if (ppc_is_slice(shape)) {
        ppc_emit_slice_value(ctx, init);
        ppc_st_fp(ctx, PPC_A0, base_off);
        ppc_st_fp(ctx, PPC_A1, base_off - 8);
        return;
    }
    if (init->kind == EXPRESSION_CALL && ppc_is_sret(shape)) {
        ppc_emit_call_into(ctx, init, base_off, false);
        return;
    }
    if (init->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY) {
        ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, init->string.bytes, init->string.length));
        ppc_sub_fp(ctx, PPC_A0, base_off);
        int32_t n = (int32_t)init->string.length + 1;
        if (n > sz) { n = sz; }
        ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, n);
        return;
    }
    if (init->kind != EXPRESSION_LIST) {
        ppc_emit_addr(ctx, init);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_sub_fp(ctx, PPC_A0, base_off);
        ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, sz);
        return;
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
            const Field *f = LIST_AT(shape->structure->fields, Field, i);
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (ppc_is_slice(f->shape)) {
                ppc_emit_slice_value(ctx, item);
                ppc_st_fp(ctx, PPC_A0, base_off - f->offset);
                ppc_st_fp(ctx, PPC_A1, base_off - f->offset - 8);
            } else if (is_aggregate(f->shape->kind)) {
                ppc_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
            } else {
                ppc_emit_expr(ctx, item);
                ppc_emit_cast(ctx, item->type, f->shape->kind);
                ppc_sub_fp(ctx, PPC_A1, base_off - f->offset);
                ppc_store_a1(ctx, f->shape->kind);
            }
        }
    } else if (shape->kind == TYPE_ARRAY) {
        int32_t esize = shape_size(shape->element);
        for (int i = 0; i < init->list.count; i++) {
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (is_aggregate(shape->element->kind)) {
                ppc_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
            } else {
                ppc_emit_expr(ctx, item);
                ppc_emit_cast(ctx, item->type, shape->element->kind);
                ppc_sub_fp(ctx, PPC_A1, base_off - i * esize);
                ppc_store_a1(ctx, shape->element->kind);
            }
        }
    }
}
