#include "codegen/elf64/mips64/m64_internal.h"

void m64_emit_function(M64Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->defer_count = 0;
    ctx->epilogue_label = m64_new_label(ctx);
    bool has_sret = m64_is_sret(fn->return_shape);
    if (has_sret) {
        ctx->frame_size += 8;
        ctx->sret_off = ctx->frame_size;
    } else {
        ctx->sret_off = 0;
    }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        bool slice = m64_is_slice(p->shape);
        bool is_ref = p->symbol->is_reference || p->type == TYPE_STRUCT ||
                      (p->shape != NULL && p->shape->kind == TYPE_ARRAY && p->shape->count >= 0);
        ctx->frame_size += slice ? 16 : 8;
        m64_add_var(ctx, (M64Var){p->symbol, ctx->frame_size, slice, is_ref});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int32_t sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        m64_add_var(ctx, (M64Var){sym, ctx->frame_size, m64_is_slice(sym->shape), sym->is_reference});
    }
    ctx->frame_size = m64_align16(ctx->frame_size);
    ctx->sret_base = ctx->frame_size;
    ctx->sret_cursor = ctx->sret_base;
    ctx->frame_size += m64_align16(m64_scan_stmt_sret(fn->body) + 64);
    ctx->sret_end = ctx->frame_size;

    m64_bind_label(ctx, label);
    m64_daddiu(ctx, M_SP, M_SP, -16);
    m64_sd(ctx, M_RA, M_SP, 8);
    m64_sd(ctx, M_FP, M_SP, 0);
    m64_mov(ctx, M_FP, M_SP);
    if (ctx->frame_size > 0) {
        if (ctx->frame_size <= 32767) {
            m64_daddiu(ctx, M_SP, M_SP, (int16_t)(-ctx->frame_size));
        } else {
            m64_li64(ctx, M_AT, (uint64_t)ctx->frame_size);
            m64_dsubu(ctx, M_SP, M_SP, M_AT);
        }
    }
    if (has_sret) { m64_st_fp(ctx, M_A0, ctx->sret_off); }
    int ireg = has_sret ? M_A1 : M_A0;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        M64Var *v = m64_find_var(ctx, p->symbol);
        if (m64_is_slice(p->shape)) {
            for (int k = 0; k < 2; k++) {
                if (ireg <= M_A7) {
                    m64_st_fp(ctx, (uint8_t)ireg++, v->offset - k * 8);
                } else {
                    m64_ld_fp(ctx, M_T0, -16 - stacked++ * 8);
                    m64_st_fp(ctx, M_T0, v->offset - k * 8);
                }
            }
        } else if (is_floating(p->type)) {
            if (freg < 8) {
                m64_sub_fp(ctx, M_T0, v->offset);
                m64_sdc1(ctx, (uint8_t)(MF_ARG0 + freg++), M_T0, 0);
            } else {
                m64_ld_fp(ctx, M_T0, -16 - stacked++ * 8);
                m64_st_fp(ctx, M_T0, v->offset);
            }
        } else if (ireg <= M_A7) {
            m64_st_fp(ctx, (uint8_t)ireg++, v->offset);
        } else {
            m64_ld_fp(ctx, M_T0, -16 - stacked++ * 8);
            m64_st_fp(ctx, M_T0, v->offset);
        }
    }
    m64_emit_stmt(ctx, fn->body);
    m64_emit_defers(ctx);
    m64_bind_label(ctx, ctx->epilogue_label);
    m64_mov(ctx, M_SP, M_FP);
    m64_ld(ctx, M_RA, M_SP, 8);
    m64_ld(ctx, M_FP, M_SP, 0);
    m64_daddiu(ctx, M_SP, M_SP, 16);
    m64_jr(ctx, M_RA);
}
