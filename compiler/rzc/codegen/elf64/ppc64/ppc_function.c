#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_function(PPCCtx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->defer_count = 0;
    ctx->epilogue_label = ppc_new_label(ctx);
    bool has_sret = ppc_is_sret(fn->return_shape);
    if (has_sret) {
        ctx->frame_size += 8;
        ctx->sret_off = ctx->frame_size;
    } else {
        ctx->sret_off = 0;
    }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        bool slice = ppc_is_slice(p->shape);
        bool is_ref = p->symbol->is_reference || p->type == TYPE_STRUCT ||
                      (p->shape != NULL && p->shape->kind == TYPE_ARRAY && p->shape->count >= 0);
        ctx->frame_size += slice ? 16 : 8;
        ppc_add_var(ctx, (PPCVar){p->symbol, ctx->frame_size, slice, is_ref});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int32_t sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        ppc_add_var(ctx, (PPCVar){sym, ctx->frame_size, ppc_is_slice(sym->shape), sym->is_reference});
    }
    ctx->frame_size = ppc_align16(ctx->frame_size);
    ctx->sret_base = ctx->frame_size;
    ctx->sret_cursor = ctx->sret_base;
    ctx->frame_size += ppc_align16(ppc_scan_stmt_sret(fn->body) + 64);
    ctx->sret_end = ctx->frame_size;

    int32_t total = ppc_align16(32 + ctx->frame_size + 32);
    ppc_bind_label(ctx, label);
    ppc_prologue_leaf(ctx, total);
    if (has_sret) {
        ppc_st_fp(ctx, PPC_A0, ctx->sret_off);
    }
    int ireg = has_sret ? 4 : 3;
    int freg = 1;
    int stacked = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        PPCVar *v = ppc_find_var(ctx, p->symbol);
        if (ppc_is_slice(p->shape)) {
            for (int k = 0; k < 2; k++) {
                if (ireg <= 10) {
                    ppc_st_fp(ctx, (uint8_t)ireg++, v->offset - k * 8);
                } else {
                    ppc_ld(ctx, PPC_T1, PPC_FP, 96 + stacked++ * 8);
                    ppc_st_fp(ctx, PPC_T1, v->offset - k * 8);
                }
            }
        } else if (is_floating(p->type)) {
            if (freg <= 8) {
                ppc_sub_fp(ctx, PPC_T1, v->offset);
                ppc_stfd(ctx, (uint8_t)freg++, PPC_T1, 0);
            } else {
                ppc_ld(ctx, PPC_T1, PPC_FP, 96 + stacked++ * 8);
                ppc_st_fp(ctx, PPC_T1, v->offset);
            }
        } else if (ireg <= 10) {
            ppc_st_fp(ctx, (uint8_t)ireg++, v->offset);
        } else {
            ppc_ld(ctx, PPC_T1, PPC_FP, 96 + stacked++ * 8);
            ppc_st_fp(ctx, PPC_T1, v->offset);
        }
    }
    ppc_emit_stmt(ctx, fn->body);
    ppc_emit_defers(ctx);
    ppc_bind_label(ctx, ctx->epilogue_label);
    ppc_epilogue_leaf(ctx);
}
