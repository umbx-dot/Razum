#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_function(S64Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->defer_count = 0;
    ctx->epilogue_label = s64_new_label(ctx);
    bool has_sret = s64_is_sret(fn->return_shape);
    if (has_sret) {
        ctx->frame_size += 8;
        ctx->sret_off = ctx->frame_size;
    } else {
        ctx->sret_off = 0;
    }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        bool slice = s64_is_slice(p->shape);
        bool is_ref = p->symbol->is_reference || p->type == TYPE_STRUCT ||
                      (p->shape != NULL && p->shape->kind == TYPE_ARRAY && p->shape->count >= 0);
        ctx->frame_size += slice ? 16 : 8;
        s64_add_var(ctx, (S64Var){p->symbol, ctx->frame_size, slice, is_ref});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int32_t sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        s64_add_var(ctx, (S64Var){sym, ctx->frame_size, s64_is_slice(sym->shape), sym->is_reference});
    }
    ctx->frame_size = s64_align16(ctx->frame_size);
    ctx->sret_base = ctx->frame_size;
    ctx->sret_cursor = ctx->sret_base;
    ctx->frame_size += s64_align16(s64_scan_stmt_sret(fn->body) + 64);
    ctx->sret_end = ctx->frame_size;
    int32_t total_frame = s64_align16(S64_FRAME_MIN + ctx->frame_size);

    s64_bind_label(ctx, label);
    s64_save(ctx, total_frame);
    if (has_sret) { s64_st_fp(ctx, S_I0, ctx->sret_off); }
    int ireg = has_sret ? S_I1 : S_I0;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        S64Var *v = s64_find_var(ctx, p->symbol);
        if (s64_is_slice(p->shape)) {
            for (int k = 0; k < 2; k++) {
                if (ireg <= S_I5) {
                    s64_st_fp(ctx, (uint8_t)ireg++, v->offset - k * 8);
                } else {
                    s64_ld_fp(ctx, S_G2, -(176 + stacked++ * 8));
                    s64_st_fp(ctx, S_G2, v->offset - k * 8);
                }
            }
        } else if (is_floating(p->type)) {
            if (freg < 8) {
                s64_sub_fp(ctx, S_G2, v->offset);
                s64_std(ctx, (uint8_t)(freg * 2), S_G2, 0);
                freg++;
            } else {
                s64_ld_fp(ctx, S_G2, -(176 + stacked++ * 8));
                s64_st_fp(ctx, S_G2, v->offset);
            }
        } else if (ireg <= S_I5) {
            s64_st_fp(ctx, (uint8_t)ireg++, v->offset);
        } else {
            s64_ld_fp(ctx, S_G2, -(176 + stacked++ * 8));
            s64_st_fp(ctx, S_G2, v->offset);
        }
    }
    s64_emit_stmt(ctx, fn->body);
    s64_emit_defers(ctx);
    s64_bind_label(ctx, ctx->epilogue_label);
    s64_ret_restore(ctx);
}
