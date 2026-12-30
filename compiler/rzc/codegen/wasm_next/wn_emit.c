#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "common/arena.h"

static void collect_globals(WnCtx *ctx, const Program *program) {
    ctx->globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx->globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        int sz = shape_size(g->shape);
        int al = shape_alignment(g->shape);
        uint32_t addr = wn_add_data(ctx, NULL, (size_t)sz, (uint32_t)(al < 8 ? 8 : al));
        ctx->globals[ctx->global_count++] = (WnGlobal){g, addr};
    }
}

static void init_globals(WnCtx *ctx) {
    for (int i = 0; i < ctx->global_count; i++) {
        const GlobalVariable *g = ctx->globals[i].global;
        wn_emit_global_init(ctx, ctx->globals[i].address - WN_DATA_BASE, g->shape, g->initial);
    }
}

static const Function *collect_functions(WnCtx *ctx, const Program *program, uint32_t *main_idx) {
    ctx->funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx->funcs);
    const Function *main_fn = NULL;
    uint32_t next_fn = ctx->user_base;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (!fn->is_used && !fn->is_exported) { continue; }
        if (fn->body == NULL || wn_skip_builtin(fn)) { continue; }
        uint32_t idx = next_fn++;
        uint32_t tidx = (uint32_t)(ctx->user_base + (uint32_t)ctx->func_count);
        uint32_t tbl = (uint32_t)(1 + ctx->func_count);
        ctx->funcs[ctx->func_count++] = (WnFunc){fn, idx, tidx, tbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            *main_idx = idx;
        }
    }
    return main_fn;
}

static TextBuffer emit_core_module(const Program *program, bool is_wasm64, bool is_wasip2) {
    mark_used_functions((Program *)program);
    uint32_t imp_count = is_wasip2 ? WN_P2_COUNT : WN_P1_COUNT;
    WnCtx ctx = {
        .program = program,
        .is_wasm64 = is_wasm64,
        .is_wasip2 = is_wasip2,
        .import_count = imp_count,
        .rt_base = imp_count,
        .user_base = imp_count + WN_RT_COUNT,
    };
    collect_globals(&ctx, program);
    uint32_t main_idx = 0;
    const Function *main_fn = collect_functions(&ctx, program, &main_idx);
    uint32_t extra_fn_count = (main_fn != NULL ? 1u : 0u) + (is_wasip2 ? 1u : 0u);
    ctx.start_fn_idx = ctx.user_base + (uint32_t)ctx.func_count;
    ctx.cabi_fn_idx = ctx.start_fn_idx + (main_fn != NULL ? 1u : 0u);
    ctx.extra_type_base = ctx.user_base + (uint32_t)ctx.func_count + extra_fn_count;
    init_globals(&ctx);

    TextBuffer code_sec = {0};
    uint32_t def_count = WN_RT_COUNT + (uint32_t)ctx.func_count + extra_fn_count;
    wn_u32(&code_sec, def_count);
    wn_emit_rt_bodies(&ctx, &code_sec);
    for (int i = 0; i < ctx.func_count; i++) {
        wn_emit_user_fn(&ctx, ctx.funcs[i].function, &code_sec);
    }
    if (main_fn != NULL) { wn_rt_start_body(&ctx, main_fn, main_idx, &code_sec); }
    if (is_wasip2) { wn_rt_cabi_realloc(&ctx, &code_sec); }

    TextBuffer type_sec = {0};
    wn_u32(&type_sec, ctx.extra_type_base + (uint32_t)ctx.extra_sig_count);
    wn_emit_import_types(&ctx, &type_sec);
    wn_emit_rt_types(&ctx, &type_sec);
    wn_emit_user_types(&ctx, main_fn != NULL, &type_sec);

    TextBuffer imp_sec = {0};
    wn_emit_imports(&ctx, &imp_sec);

    TextBuffer func_sec = {0};
    wn_u32(&func_sec, def_count);
    for (uint32_t i = 0; i < WN_RT_COUNT; i++) { wn_u32(&func_sec, ctx.rt_base + i); }
    for (int i = 0; i < ctx.func_count; i++) { wn_u32(&func_sec, ctx.funcs[i].type_index); }
    if (main_fn != NULL) { wn_u32(&func_sec, ctx.start_fn_idx); }
    if (is_wasip2) { wn_u32(&func_sec, ctx.cabi_fn_idx); }

    uint32_t table_size = (uint32_t)(1 + ctx.func_count);
    TextBuffer tbl_sec = {0};
    wn_u32(&tbl_sec, 1); wn_byte(&tbl_sec, 0x70); wn_byte(&tbl_sec, 0x00); wn_u32(&tbl_sec, table_size);

    uint64_t heap_base = ((uint64_t)WN_DATA_BASE + (uint64_t)ctx.data.length + 15ULL) & ~15ULL;
    uint64_t pages = (heap_base + 65535ULL) / 65536ULL + 2ULL;
    TextBuffer mem_sec = {0};
    wn_u32(&mem_sec, 1);
    wn_byte(&mem_sec, is_wasm64 ? 0x04 : 0x00);
    if (is_wasm64) { wn_u64(&mem_sec, pages); } else { wn_u32(&mem_sec, (uint32_t)pages); }

    TextBuffer glob_sec = {0};
    wn_u32(&glob_sec, 2);
    wn_byte(&glob_sec, wn_ptr_t(&ctx)); wn_byte(&glob_sec, 0x01);
    wn_ptr_const(&ctx, &glob_sec, WN_STACK_TOP); wn_byte(&glob_sec, 0x0B);
    wn_byte(&glob_sec, wn_ptr_t(&ctx)); wn_byte(&glob_sec, 0x01);
    wn_ptr_const(&ctx, &glob_sec, (int64_t)heap_base); wn_byte(&glob_sec, 0x0B);

    TextBuffer exp_sec = {0};
    uint32_t exp_count = 1u + (main_fn != NULL ? (is_wasip2 ? 2u : 1u) : 0u) + (is_wasip2 ? 1u : 0u);
    for (int i = 0; i < ctx.func_count; i++) { if (ctx.funcs[i].function->is_exported) { exp_count++; } }
    wn_u32(&exp_sec, exp_count);
    wn_str(&exp_sec, "memory"); wn_byte(&exp_sec, 0x02); wn_u32(&exp_sec, 0);
    if (is_wasip2) { wn_str(&exp_sec, "cabi_realloc"); wn_byte(&exp_sec, 0x00); wn_u32(&exp_sec, ctx.cabi_fn_idx); }
    if (main_fn != NULL) {
        wn_str(&exp_sec, "_start"); wn_byte(&exp_sec, 0x00); wn_u32(&exp_sec, ctx.start_fn_idx);
        if (is_wasip2) { wn_str(&exp_sec, "wasi:cli/run@0.2.0#run"); wn_byte(&exp_sec, 0x00); wn_u32(&exp_sec, ctx.start_fn_idx); }
    }
    for (int i = 0; i < ctx.func_count; i++) {
        if (ctx.funcs[i].function->is_exported) {
            wn_str(&exp_sec, ctx.funcs[i].function->name); wn_byte(&exp_sec, 0x00); wn_u32(&exp_sec, ctx.funcs[i].func_index);
        }
    }

    TextBuffer elem_sec = {0};
    if (ctx.func_count > 0) {
        wn_u32(&elem_sec, 1); wn_u32(&elem_sec, 0);
        wn_i32_const(&elem_sec, 1); wn_byte(&elem_sec, 0x0B);
        wn_u32(&elem_sec, (uint32_t)ctx.func_count);
        for (int i = 0; i < ctx.func_count; i++) { wn_u32(&elem_sec, ctx.funcs[i].func_index); }
    }

    TextBuffer data_sec = {0};
    if (ctx.data.length > 0) {
        wn_u32(&data_sec, 1); wn_u32(&data_sec, 0);
        wn_ptr_const(&ctx, &data_sec, WN_DATA_BASE); wn_byte(&data_sec, 0x0B);
        wn_u32(&data_sec, (uint32_t)ctx.data.length);
        text_append_bytes(&data_sec, ctx.data.data, ctx.data.length);
    }

    TextBuffer mod = {0};
    static const uint8_t HDR[8] = {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00};
    text_append_bytes(&mod, (const char *)HDR, 8);
    wn_section(&mod, 1, &type_sec);
    wn_section(&mod, 2, &imp_sec);
    wn_section(&mod, 3, &func_sec);
    wn_section(&mod, 4, &tbl_sec);
    wn_section(&mod, 5, &mem_sec);
    wn_section(&mod, 6, &glob_sec);
    wn_section(&mod, 7, &exp_sec);
    if (elem_sec.length > 0) { wn_section(&mod, 9, &elem_sec); }
    wn_section(&mod, 10, &code_sec);
    if (data_sec.length > 0) { wn_section(&mod, 11, &data_sec); }

    free(type_sec.data); free(imp_sec.data); free(func_sec.data);
    free(tbl_sec.data); free(mem_sec.data); free(glob_sec.data);
    free(exp_sec.data); free(elem_sec.data); free(code_sec.data);
    free(data_sec.data); free(ctx.data.data); free(ctx.vars);
    free(ctx.local_types); free(ctx.extra_sigs);
    if (ctx.has_error) { free(mod.data); return (TextBuffer){0}; }
    return mod;
}

TextBuffer emit_wasm64_program(const Program *program) {
    return emit_core_module(program, true, false);
}

TextBuffer emit_wasip2_program(const Program *program) {
    TextBuffer core = emit_core_module(program, false, true);
    if (core.data == NULL) { return core; }
    TextBuffer comp = {0};
    static const uint8_t CHDR[8] = {0x00, 0x61, 0x73, 0x6D, 0x0D, 0x00, 0x01, 0x00};
    text_append_bytes(&comp, (const char *)CHDR, 8);
    wn_section(&comp, 1, &core);
    TextBuffer exp = {0};
    wn_u32(&exp, 1);
    wn_byte(&exp, 0x00);
    wn_str(&exp, "wasi:cli/run@0.2.0");
    wn_byte(&exp, 0x00);
    wn_byte(&exp, 0x11);
    wn_u32(&exp, 0);
    wn_byte(&exp, 0x00);
    wn_section(&comp, 11, &exp);
    TextBuffer meta = {0};
    wn_str(&meta, "razum:wasip2");
    wn_str(&meta, "wasi:cli/run@0.2.0");
    wn_str(&meta, "memory");
    wn_str(&meta, "cabi_realloc");
    wn_section(&comp, 0, &meta);
    free(core.data); free(exp.data); free(meta.data);
    return comp;
}
