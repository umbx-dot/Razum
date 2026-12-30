#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_zero_bytes(S390Ctx *ctx, int32_t size) {
    TextBuffer *c = &ctx->code;
    if (size <= 0) { return; }
    s390_push_r2(c);
    s390_li64(c, 3, (uint64_t)size);
    s390_brasl(ctx, ctx->rt_memset);
    s390_pop_r2(c);
}

void s390_emit_copy_bytes(S390Ctx *ctx, int32_t size) {
    TextBuffer *c = &ctx->code;
    if (size <= 0) { return; }
    s390_li64(c, 4, (uint64_t)size);
    s390_brasl(ctx, ctx->rt_memcpy);
}

void s390_emit_slice_expr(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_NEW) { s390_emit_expr(ctx, expr); return; }
    if (expr->kind == EXPRESSION_LIST) {
        int count = expr->list.count;
        const Shape *elem = expr->shape != NULL ? expr->shape->element : NULL;
        int esz = elem != NULL ? shape_size(elem) : 8;
        if (esz < 1) { esz = 1; }
        int64_t bytes = (int64_t)count * (int64_t)esz;
        s390_li64(c, 2, (uint64_t)(bytes > 0 ? bytes : 1));
        s390_brasl(ctx, ctx->rt_alloc);
        s390_push_r2(c);
        for (int i = 0; i < count; i++) {
            const Expression *item = LIST_AT(expr->list, Expression, i);
            int off = i * esz;
            if (is_aggregate(elem->kind) && !s390_is_slice(elem)) {
                s390_emit_addr(ctx, item);
                s390_rre(c, 0xB904u, 3, 2);
                s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
                if (off != 0) { s390_agfi(c, 2, off); }
                s390_emit_copy_bytes(ctx, esz);
            } else {
                s390_emit_expr(ctx, item);
                s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 0);
                if (off != 0) { s390_agfi(c, 3, off); }
                s390_store_r3(c, elem->kind);
            }
        }
        s390_pop_r2(c);
        s390_li64(c, 3, (uint64_t)count);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice) { s390_emit_subslice(ctx, expr); return; }
        if (expr->call.is_append) { s390_emit_append(ctx, expr); return; }
        if (expr->call.shrinks_array) { s390_emit_shrink(ctx, expr); return; }
        s390_emit_call(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int lf = s390_new_label(ctx);
        int le = s390_new_label(ctx);
        s390_emit_expr(ctx, expr->conditional.condition);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 8, lf);
        s390_emit_slice_expr(ctx, expr->conditional.when_true);
        s390_brcl(ctx, 15, le);
        s390_bind_label(ctx, lf);
        s390_emit_slice_expr(ctx, expr->conditional.when_false);
        s390_bind_label(ctx, le);
        return;
    }
    if (expr->shape != NULL && expr->shape->kind == TYPE_ARRAY && expr->shape->count >= 0) {
        s390_emit_addr(ctx, expr);
        s390_li64(c, 3, (uint64_t)expr->shape->count);
        return;
    }
    if (expr->type == TYPE_POINTER && expr->shape == NULL) {
        s390_li64(c, 2, 0);
        s390_li64(c, 3, 0);
        return;
    }
    s390_emit_addr(ctx, expr);
    s390_rxy(c, 0xE3, 0x04, 3, 0, 2, 8);
    s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0);
}

void s390_emit_fill_aggregate(S390Ctx *ctx, int32_t base_disp, const Shape *shape, const Expression *init) {
    TextBuffer *c = &ctx->code;
    if (init == NULL || shape == NULL) { return; }
    if (shape->kind == TYPE_ARRAY && init->kind == EXPRESSION_STRING) {
        s390_rre(c, 0xB904u, 2, 11);
        s390_agfi(c, 2, base_disp);
        s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, init->string.bytes, init->string.length));
        size_t cap = (size_t)shape_size(shape);
        size_t n = init->string.length < cap ? init->string.length : cap;
        if (n > 0) { s390_emit_copy_bytes(ctx, (int32_t)n); }
        return;
    }
    if (init->kind != EXPRESSION_LIST) {
        if (s390_is_slice(shape)) {
            s390_emit_slice_expr(ctx, init);
            s390_store_frame_g(c, 2, base_disp);
            s390_store_frame_g(c, 3, base_disp + 8);
        } else if (is_aggregate(shape->kind)) {
            s390_emit_addr(ctx, init);
            s390_rre(c, 0xB904u, 3, 2);
            s390_rre(c, 0xB904u, 2, 11);
            s390_agfi(c, 2, base_disp);
            s390_emit_copy_bytes(ctx, shape_size(shape));
        } else {
            s390_emit_expr(ctx, init);
            s390_rre(c, 0xB904u, 3, 11);
            s390_agfi(c, 3, base_disp);
            s390_store_r3(c, shape->kind);
        }
        return;
    }
    for (int i = 0; i < init->list.count; i++) {
        const Expression *item = LIST_AT(init->list, Expression, i);
        if (shape->kind == TYPE_ARRAY) {
            s390_emit_fill_aggregate(ctx, base_disp + i * shape_size(shape->element), shape->element, item);
        } else if (shape->kind == TYPE_STRUCT && shape->structure != NULL && i < shape->structure->fields.count) {
            const Field *f = LIST_AT(shape->structure->fields, Field, i);
            s390_emit_fill_aggregate(ctx, base_disp + f->offset, f->shape, item);
        }
    }
}

void s390_emit_append(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const Expression *base = LIST_AT(expr->call.arguments, Expression, 0);
    const Shape *elem = expr->shape != NULL ? expr->shape->element : NULL;
    int esz = elem != NULL ? shape_size(elem) : 8;
    int added = expr->call.arguments.count - 1;
    s390_emit_slice_expr(ctx, base);
    s390_push_r2(c);
    s390_push_r(c, 3);
    s390_rre(c, 0xB904u, 2, 3);
    s390_agfi(c, 2, added);
    s390_push_r2(c);
    s390_li64(c, 4, (uint64_t)esz);
    s390_rre(c, 0xB90Cu, 2, 4);
    s390_brasl(ctx, ctx->rt_alloc);
    s390_push_r2(c);
    s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 24);
    s390_rxy(c, 0xE3, 0x04, 4, 0, 15, 16);
    if (esz != 1) { s390_li64(c, 5, (uint64_t)esz); s390_rre(c, 0xB90Cu, 4, 5); }
    s390_brasl(ctx, ctx->rt_memcpy);
    for (int j = 0; j < added; j++) {
        const Expression *item = LIST_AT(expr->call.arguments, Expression, j + 1);
        s390_emit_expr(ctx, item);
        s390_rxy(c, 0xE3, 0x04, 4, 0, 15, 16);
        s390_agfi(c, 4, j);
        if (esz != 1) { s390_li64(c, 5, (uint64_t)esz); s390_rre(c, 0xB90Cu, 4, 5); }
        s390_rxy(c, 0xE3, 0x04, 3, 0, 15, 0);
        s390_rre(c, 0xB908u, 3, 4);
        s390_store_r3(c, elem != NULL ? elem->kind : TYPE_LONG);
    }
    s390_pop_r2(c);
    s390_pop_r3(c);
    s390_agfi(c, 15, 16);
}
