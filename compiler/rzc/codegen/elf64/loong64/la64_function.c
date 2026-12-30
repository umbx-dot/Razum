#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_function(LA64Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->defer_count = 0;
    ctx->epilogue_label = la64_new_label(ctx);
    bool has_sret = la64_is_sret(fn->return_shape);
    if (has_sret) {
        ctx->frame_size += 8;
        ctx->sret_off = ctx->frame_size;
    } else {
        ctx->sret_off = 0;
    }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        bool slice = la64_is_slice(p->shape);
        bool is_ref = p->symbol->is_reference || p->type == TYPE_STRUCT ||
                      (p->shape != NULL && p->shape->kind == TYPE_ARRAY && p->shape->count >= 0);
        ctx->frame_size += slice ? 16 : 8;
        la64_add_var(ctx, (LA64Var){p->symbol, ctx->frame_size, slice, is_ref});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int32_t sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        la64_add_var(ctx, (LA64Var){sym, ctx->frame_size, la64_is_slice(sym->shape), sym->is_reference});
    }
    ctx->frame_size = la64_align16(ctx->frame_size);
    ctx->sret_base = ctx->frame_size;
    ctx->sret_cursor = ctx->sret_base;
    ctx->frame_size += la64_align16(la64_scan_stmt_sret(fn->body) + 64);
    ctx->sret_end = ctx->frame_size;

    TextBuffer *c = &ctx->code;
    la64_bind_label(ctx, label);
    la64_b4(c, 0x02FFC063u);
    la64_b4(c, 0x29C02061u);
    la64_b4(c, 0x29C00076u);
    la64_b4(c, 0x00150076u);
    if (ctx->frame_size > 0) {
        if (ctx->frame_size <= 2047) {
            uint32_t imm = (uint32_t)(-ctx->frame_size) & 0xFFFu;
            la64_b4(c, 0x02C00063u | (imm << 10));
        } else {
            la64_li64(c, 12, (uint64_t)ctx->frame_size);
            la64_b4(c, 0x0011B063u);
        }
    }
    if (has_sret) {
        la64_st_fp(c, 4, ctx->sret_off);
    }
    int ireg = has_sret ? 5 : 4;
    int freg = 0;
    int stacked = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        LA64Var *v = la64_find_var(ctx, p->symbol);
        if (la64_is_slice(p->shape)) {
            for (int k = 0; k < 2; k++) {
                if (ireg <= 11) {
                    la64_st_fp(c, (uint8_t)ireg++, v->offset - k * 8);
                } else {
                    la64_ld_fp(c, 12, -16 - stacked++ * 8);
                    la64_st_fp(c, 12, v->offset - k * 8);
                }
            }
        } else if (is_floating(p->type)) {
            if (freg < 8) {
                la64_sub_fp(c, 12, v->offset);
                la64_b4(c, 0x2BC00180u | (uint32_t)freg++);
            } else {
                la64_ld_fp(c, 12, -16 - stacked++ * 8);
                la64_st_fp(c, 12, v->offset);
            }
        } else if (ireg <= 11) {
            la64_st_fp(c, (uint8_t)ireg++, v->offset);
        } else {
            la64_ld_fp(c, 12, -16 - stacked++ * 8);
            la64_st_fp(c, 12, v->offset);
        }
    }
    la64_emit_stmt(ctx, fn->body);
    la64_emit_defers(ctx);
    la64_bind_label(ctx, ctx->epilogue_label);
    la64_b4(c, 0x001502C3u);
    la64_b4(c, 0x28C02061u);
    la64_b4(c, 0x28C00076u);
    la64_b4(c, 0x02C04063u);
    la64_b4(c, 0x4C000020u);
}
