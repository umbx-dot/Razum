#include "codegen/elf64/sparc64/s64_internal.h"

static void s64_store_elem_ptr(S64Ctx *ctx, const Shape *elem, const Expression *item, uint8_t base_reg, int32_t byte_off) {
    if (is_aggregate(elem->kind)) {
        s64_li64(ctx, S_G2, (uint64_t)(int64_t)byte_off);
        s64_alu_r(ctx, 0x00u, S_G3, base_reg, S_G2);
        s64_push(ctx, S_G3);
        s64_emit_expr(ctx, item);
        s64_pop(ctx, S_O1);
        s64_emit_copy_bytes(ctx, S_O1, S_O0, shape_size(elem));
        return;
    }
    s64_push(ctx, base_reg);
    s64_emit_expr(ctx, item);
    s64_emit_cast(ctx, item->type, elem->kind);
    s64_pop(ctx, S_O1);
    if (byte_off != 0) {
        s64_li64(ctx, S_G2, (uint64_t)(int64_t)byte_off);
        s64_alu_r(ctx, 0x00u, S_O1, S_O1, S_G2);
    }
    s64_store_o1(ctx, elem->kind);
}

void s64_emit_list_expr(S64Ctx *ctx, const Expression *expr) {
    const Shape *shape = expr->shape;
    int32_t count = expr->list.count;
    if (s64_is_slice(shape)) {
        int32_t esize = shape_size(shape->element);
        int32_t bytes = count * esize;
        s64_li64(ctx, S_O0, (uint64_t)(bytes > 0 ? bytes : 1));
        s64_call(ctx, ctx->rt_alloc);
        s64_push(ctx, S_O0);
        for (int i = 0; i < count; i++) {
            const Expression *item = LIST_AT(expr->list, Expression, i);
            s64_ldx(ctx, S_G4, S_SP, S64_BIAS);
            s64_store_elem_ptr(ctx, shape->element, item, S_G4, i * esize);
        }
        s64_pop(ctx, S_O0);
        s64_li64(ctx, S_O1, (uint64_t)count);
        return;
    }
    int32_t total = shape_size(shape);
    int32_t tmp = s64_alloc_sret_tmp(ctx, total > 0 ? total : 8);
    s64_emit_init_agg(ctx, tmp, shape, expr);
    s64_sub_fp(ctx, S_O0, tmp);
}

void s64_emit_init_agg(S64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    int32_t sz = shape_size(shape);
    s64_sub_fp(ctx, S_O0, base_off);
    s64_emit_zero_bytes(ctx, S_O0, sz);
    if (init == NULL) { return; }
    if (s64_is_slice(shape)) {
        s64_emit_slice_value(ctx, init);
        s64_st_fp(ctx, S_O0, base_off);
        s64_st_fp(ctx, S_O1, base_off - 8);
        return;
    }
    if (init->kind == EXPRESSION_CALL && s64_is_sret(shape)) {
        s64_emit_call_into(ctx, init, base_off, false);
        return;
    }
    if (init->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY) {
        s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, init->string.bytes, init->string.length));
        s64_sub_fp(ctx, S_O0, base_off);
        int32_t n = (int32_t)init->string.length + 1;
        if (n > sz) { n = sz; }
        s64_emit_copy_bytes(ctx, S_O0, S_O1, n);
        return;
    }
    if (init->kind != EXPRESSION_LIST) {
        s64_emit_addr(ctx, init);
        s64_mov(ctx, S_O1, S_O0);
        s64_sub_fp(ctx, S_O0, base_off);
        s64_emit_copy_bytes(ctx, S_O0, S_O1, sz);
        return;
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
            const Field *f = LIST_AT(shape->structure->fields, Field, i);
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (s64_is_slice(f->shape)) {
                s64_emit_slice_value(ctx, item);
                s64_st_fp(ctx, S_O0, base_off - f->offset);
                s64_st_fp(ctx, S_O1, base_off - f->offset - 8);
            } else if (is_aggregate(f->shape->kind)) {
                s64_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
            } else {
                s64_emit_expr(ctx, item);
                s64_emit_cast(ctx, item->type, f->shape->kind);
                s64_sub_fp(ctx, S_O1, base_off - f->offset);
                s64_store_o1(ctx, f->shape->kind);
            }
        }
    } else if (shape->kind == TYPE_ARRAY) {
        int32_t esize = shape_size(shape->element);
        for (int i = 0; i < init->list.count; i++) {
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (is_aggregate(shape->element->kind)) {
                s64_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
            } else {
                s64_emit_expr(ctx, item);
                s64_emit_cast(ctx, item->type, shape->element->kind);
                s64_sub_fp(ctx, S_O1, base_off - i * esize);
                s64_store_o1(ctx, shape->element->kind);
            }
        }
    }
}
