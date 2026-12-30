#include "codegen/elf64/loong64/la64_internal.h"

static void la64_store_elem_ptr(LA64Ctx *ctx, const Shape *elem, const Expression *item, uint8_t base_reg, int32_t byte_off) {
    TextBuffer *c = &ctx->code;
    if (is_aggregate(elem->kind)) {
        la64_li64(c, 12, (uint64_t)(int64_t)byte_off);
        la64_b4(c, 0x0010B004u | ((uint32_t)base_reg << 5));
        la64_push_a0(c);
        la64_emit_expr(ctx, item);
        la64_pop_a1(c);
        la64_emit_copy_bytes(ctx, 5, 4, shape_size(elem));
        return;
    }
    la64_push_reg(c, base_reg);
    la64_emit_expr(ctx, item);
    la64_emit_cast(ctx, item->type, elem->kind);
    la64_pop_a1(c);
    if (byte_off != 0) {
        la64_li64(c, 12, (uint64_t)(int64_t)byte_off);
        la64_b4(c, 0x0010B0A5u);
    }
    la64_store_a1(c, elem->kind);
}

void la64_emit_list_expr(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const Shape *shape = expr->shape;
    int32_t count = expr->list.count;
    if (la64_is_slice(shape)) {
        int32_t esize = shape_size(shape->element);
        int32_t bytes = count * esize;
        la64_li64(c, 4, (uint64_t)(bytes > 0 ? bytes : 1));
        la64_bl(ctx, ctx->rt_alloc);
        la64_push_a0(c);
        for (int i = 0; i < count; i++) {
            const Expression *item = LIST_AT(expr->list, Expression, i);
            la64_b4(c, 0x28C0006Du);
            la64_store_elem_ptr(ctx, shape->element, item, 13, i * esize);
        }
        la64_pop_a0(c);
        la64_li64(c, 5, (uint64_t)count);
        return;
    }
    int32_t total = shape_size(shape);
    int32_t tmp = la64_alloc_sret_tmp(ctx, total > 0 ? total : 8);
    la64_emit_init_agg(ctx, tmp, shape, expr);
    la64_sub_fp(c, 4, tmp);
}

void la64_emit_init_agg(LA64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    TextBuffer *c = &ctx->code;
    int32_t sz = shape_size(shape);
    la64_sub_fp(c, 4, base_off);
    la64_emit_zero_bytes(ctx, 4, sz);
    if (init == NULL) {
        return;
    }
    if (la64_is_slice(shape)) {
        la64_emit_slice_value(ctx, init);
        la64_st_fp(c, 4, base_off);
        la64_st_fp(c, 5, base_off - 8);
        return;
    }
    if (init->kind == EXPRESSION_CALL && la64_is_sret(shape)) {
        la64_emit_call_into(ctx, init, base_off, false);
        return;
    }
    if (init->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY) {
        la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, init->string.bytes, init->string.length));
        la64_sub_fp(c, 4, base_off);
        int32_t n = (int32_t)init->string.length + 1;
        if (n > sz) { n = sz; }
        la64_emit_copy_bytes(ctx, 4, 5, n);
        return;
    }
    if (init->kind != EXPRESSION_LIST) {
        la64_emit_addr(ctx, init);
        la64_b4(c, 0x00150085u);
        la64_sub_fp(c, 4, base_off);
        la64_emit_copy_bytes(ctx, 4, 5, sz);
        return;
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
            const Field *f = LIST_AT(shape->structure->fields, Field, i);
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (la64_is_slice(f->shape)) {
                la64_emit_slice_value(ctx, item);
                la64_st_fp(c, 4, base_off - f->offset);
                la64_st_fp(c, 5, base_off - f->offset - 8);
            } else if (is_aggregate(f->shape->kind)) {
                la64_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
            } else {
                la64_emit_expr(ctx, item);
                la64_emit_cast(ctx, item->type, f->shape->kind);
                la64_sub_fp(c, 5, base_off - f->offset);
                la64_store_a1(c, f->shape->kind);
            }
        }
    } else if (shape->kind == TYPE_ARRAY) {
        int32_t esize = shape_size(shape->element);
        for (int i = 0; i < init->list.count; i++) {
            const Expression *item = LIST_AT(init->list, Expression, i);
            if (is_aggregate(shape->element->kind)) {
                la64_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
            } else {
                la64_emit_expr(ctx, item);
                la64_emit_cast(ctx, item->type, shape->element->kind);
                la64_sub_fp(c, 5, base_off - i * esize);
                la64_store_a1(c, shape->element->kind);
            }
        }
    }
}
