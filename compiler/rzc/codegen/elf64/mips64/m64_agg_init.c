#include "codegen/elf64/mips64/m64_internal.h"

static void m64_store_elem_ptr(M64Ctx *ctx, const Shape *elem, const Expression *item, uint8_t base_reg, int32_t byte_off) {
    if (is_aggregate(elem->kind)) {
        m64_li64(ctx, M_T0, (uint64_t)(int64_t)byte_off);
        m64_daddu(ctx, M_T1, base_reg, M_T0);
        m64_push(ctx, M_T1);
        m64_emit_expr(ctx, item);
        m64_pop(ctx, M_A1);
        m64_emit_copy_bytes(ctx, M_A1, M_V0, shape_size(elem));
        return;
    }
    m64_push(ctx, base_reg);
    m64_emit_expr(ctx, item);
    m64_emit_cast(ctx, item->type, elem->kind);
    m64_pop(ctx, M_A1);
    if (byte_off != 0) {
        m64_li64(ctx, M_T0, (uint64_t)(int64_t)byte_off);
        m64_daddu(ctx, M_A1, M_A1, M_T0);
    }
    m64_store_a1(ctx, elem->kind);
}

void m64_emit_list_expr(M64Ctx *ctx, const Expression *expr) {
    const Shape *shape = expr->shape;
    int32_t count = expr->list.count;
    if (m64_is_slice(shape)) {
        int32_t esize = shape_size(shape->element);
        int32_t bytes = count * esize;
        m64_li64(ctx, M_A0, (uint64_t)(bytes > 0 ? bytes : 1));
        m64_jal(ctx, ctx->rt_alloc);
        m64_push(ctx, M_V0);
        for (int i = 0; i < count; i++) {
            const Expression *item = LIST_AT(expr->list, Expression, i);
            m64_ld(ctx, M_T2, M_SP, 0);
            m64_store_elem_ptr(ctx, shape->element, item, M_T2, i * esize);
        }
        m64_pop(ctx, M_V0);
        m64_li64(ctx, M_V1, (uint64_t)count);
        return;
    }
    int32_t total = shape_size(shape);
    int32_t tmp = m64_alloc_sret_tmp(ctx, total > 0 ? total : 8);
    m64_emit_init_agg(ctx, tmp, shape, expr);
    m64_sub_fp(ctx, M_V0, tmp);
}

void m64_emit_init_agg(M64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    int32_t sz = shape_size(shape);
    m64_sub_fp(ctx, M_A0, base_off);
    m64_emit_zero_bytes(ctx, M_A0, sz);
    if (init == NULL) { return; }
    if (m64_is_slice(shape)) {
        m64_emit_slice_value(ctx, init);
        m64_st_fp(ctx, M_V0, base_off);
        m64_st_fp(ctx, M_V1, base_off - 8);
        return;
    }
    if (init->kind == EXPRESSION_CALL && m64_is_sret(shape)) {
        m64_emit_call_into(ctx, init, base_off, false);
        return;
    }
    if (init->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY) {
        m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, init->string.bytes, init->string.length));
        m64_sub_fp(ctx, M_A0, base_off);
        int32_t n = (int32_t)init->string.length + 1;
        if (n > sz) { n = sz; }
        m64_emit_copy_bytes(ctx, M_A0, M_A1, n);
        return;
    }
    if (init->kind != EXPRESSION_LIST) {
        m64_emit_addr(ctx, init);
        m64_mov(ctx, M_A1, M_V0);
        m64_sub_fp(ctx, M_A0, base_off);
        m64_emit_copy_bytes(ctx, M_A0, M_A1, sz);
        return;
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
            const Field *f = LIST_AT(shape->structure->fields, Field, i);
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (m64_is_slice(f->shape)) {
                m64_emit_slice_value(ctx, item);
                m64_st_fp(ctx, M_V0, base_off - f->offset);
                m64_st_fp(ctx, M_V1, base_off - f->offset - 8);
            } else if (is_aggregate(f->shape->kind)) {
                m64_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
            } else {
                m64_emit_expr(ctx, item);
                m64_emit_cast(ctx, item->type, f->shape->kind);
                m64_sub_fp(ctx, M_A1, base_off - f->offset);
                m64_store_a1(ctx, f->shape->kind);
            }
        }
    } else if (shape->kind == TYPE_ARRAY) {
        int32_t esize = shape_size(shape->element);
        for (int i = 0; i < init->list.count; i++) {
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (is_aggregate(shape->element->kind)) {
                m64_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
            } else {
                m64_emit_expr(ctx, item);
                m64_emit_cast(ctx, item->type, shape->element->kind);
                m64_sub_fp(ctx, M_A1, base_off - i * esize);
                m64_store_a1(ctx, shape->element->kind);
            }
        }
    }
}
