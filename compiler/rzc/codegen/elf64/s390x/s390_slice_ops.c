#include "codegen/elf64/s390x/s390_internal.h"

#include "lexing/token.h"

void s390_emit_subslice(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const Expression *arr = LIST_AT(expr->call.arguments, Expression, 0);
    s390_emit_slice_expr(ctx, arr);
    s390_push_r2(c);
    s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    s390_push_r2(c);
    s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
    s390_rre(c, 0xB904u, 4, 2);
    s390_pop_r3(c);
    s390_pop_r2(c);
    int esz = arr->shape != NULL && arr->shape->element != NULL ? shape_size(arr->shape->element) : 1;
    if (esz != 1) {
        s390_li64(c, 5, (uint64_t)esz);
        s390_rre(c, 0xB90Cu, 3, 5);
    }
    s390_rre(c, 0xB908u, 2, 3);
    s390_rre(c, 0xB904u, 3, 4);
}

void s390_emit_shrink(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
    s390_push_r2(c);
    s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
    s390_rre(c, 0xB904u, 3, 2);
    s390_pop_r2(c);
}

void s390_emit_map_lookup(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const PointerList *keys = expr->call.map_keys;
    const Expression *val = LIST_AT(expr->call.arguments, Expression, 0);
    s390_emit_expr(ctx, val);
    s390_push_r2(c);
    int done = s390_new_label(ctx);
    for (int i = 0; i < keys->count; i++) {
        const Token *key = LIST_AT(*keys, Token, i);
        int next = s390_new_label(ctx);
        if (val->type == TYPE_CHAR) {
            s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
            s390_li64(c, 3, (uint64_t)(unsigned char)key->string_value[0]);
            s390_rre(c, 0xB920u, 2, 3);
            s390_brcl(ctx, 7, next);
        } else {
            s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 0);
            s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, key->string_value, key->string_length));
            s390_brasl(ctx, ctx->rt_strcmp);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 7, next);
        }
        s390_li64(c, 2, expr->call.map_membership ? 1u : (uint64_t)i);
        s390_brcl(ctx, 15, done);
        s390_bind_label(ctx, next);
    }
    s390_li64(c, 2, expr->call.map_membership ? 0u : (uint64_t)-1);
    s390_bind_label(ctx, done);
    s390_agfi(c, 15, 8);
}
