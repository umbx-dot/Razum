#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_expr_cast(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const Expression *op = expr->cast.operand;
    if (s390_is_slice(op->shape)) {
        s390_emit_slice_expr(ctx, op);
        return;
    }
    s390_emit_expr(ctx, op);
    bool src_fp = is_floating(op->type);
    bool dst_fp = is_floating(expr->type);
    if (!src_fp && dst_fp) {
        s390_rre(c, 0xB3A5u, 0, 2);
        if (expr->type == TYPE_FLOAT) {
            s390_rre(c, 0xB344u, 0, 0);
            s390_rre(c, 0xB304u, 0, 0);
        }
        return;
    }
    if (src_fp && !dst_fp) {
        s390_rrf(c, 0xB3A9u, 5, 0, 2, 0);
        if (s390_is_narrow_int(expr->type)) { s390_narrow_r2(c, expr->type); }
        return;
    }
    if (src_fp && dst_fp && expr->type == TYPE_FLOAT) {
        s390_rre(c, 0xB344u, 0, 0);
        s390_rre(c, 0xB304u, 0, 0);
        return;
    }
    if (!src_fp && !dst_fp && s390_is_narrow_int(expr->type)) {
        s390_narrow_r2(c, expr->type);
    }
}

void s390_emit_expr_new(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    int esize = shape_size(expr->allocation.element);
    if (esize < 1) { esize = 1; }
    if (expr->allocation.stack_symbol != NULL) {
        S390Var *v = s390_find_var(ctx, expr->allocation.stack_symbol);
        if (v != NULL && v->buf_offset != 0) {
            s390_rre(c, 0xB904u, 2, 11);
            s390_agfi(c, 2, -v->buf_offset);
            s390_emit_zero_bytes(ctx, expr->allocation.stack_symbol->stack_buf_size);
            if (expr->allocation.count != NULL) {
                s390_push_r2(c);
                s390_emit_expr(ctx, expr->allocation.count);
                s390_rre(c, 0xB904u, 3, 2);
                s390_pop_r2(c);
            }
            return;
        }
    }
    if (expr->allocation.count != NULL) {
        s390_emit_expr(ctx, expr->allocation.count);
        s390_push_r2(c);
        s390_li64(c, 3, (uint64_t)esize);
        s390_rre(c, 0xB90Cu, 2, 3);
        s390_brasl(ctx, ctx->rt_alloc);
        s390_pop_r3(c);
        return;
    }
    s390_li64(c, 2, (uint64_t)esize);
    s390_brasl(ctx, ctx->rt_alloc);
}

void s390_emit_expr_list(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (s390_is_slice(expr->shape)) {
        s390_emit_slice_expr(ctx, expr);
        return;
    }
    int sz = shape_size(expr->shape);
    if (sz < 8) { sz = 8; }
    s390_li64(c, 2, (uint64_t)sz);
    s390_brasl(ctx, ctx->rt_alloc);
    const Shape *sh = expr->shape;
    if (sh == NULL) { return; }
    s390_push_r2(c);
    for (int i = 0; i < expr->list.count; i++) {
        const Expression *item = LIST_AT(expr->list, Expression, i);
        int off = 0;
        const Shape *esh = NULL;
        if (sh->kind == TYPE_ARRAY) {
            esh = sh->element;
            off = i * shape_size(esh);
        } else if (sh->kind == TYPE_STRUCT && sh->structure != NULL && i < sh->structure->fields.count) {
            const Field *f = LIST_AT(sh->structure->fields, Field, i);
            esh = f->shape;
            off = f->offset;
        } else {
            break;
        }
        if (s390_is_slice(esh)) {
            s390_emit_slice_expr(ctx, item);
            s390_rxy(c, 0xE3, 0x04, 4, 0, 15, 0);
            if (off != 0) { s390_agfi(c, 4, off); }
            s390_rxy(c, 0xE3, 0x24, 2, 0, 4, 0);
            s390_rxy(c, 0xE3, 0x24, 3, 0, 4, 8);
        } else if (is_aggregate(esh->kind)) {
            s390_emit_addr(ctx, item);
            s390_rre(c, 0xB904u, 3, 2);
            s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
            if (off != 0) { s390_agfi(c, 2, off); }
            s390_emit_copy_bytes(ctx, shape_size(esh));
        } else {
            s390_emit_expr(ctx, item);
            s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 0);
            if (off != 0) { s390_agfi(c, 3, off); }
            s390_store_r3(c, esh->kind);
        }
    }
    s390_pop_r2(c);
}
