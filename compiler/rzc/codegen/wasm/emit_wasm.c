#include "codegen/wasm/wasm.h"

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "common/arena.h"

static void collect_globals(WasmContext *ctx, const Program *program) {
    ctx->globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx->globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) {
            continue;
        }
        int sz = shape_size(g->shape);
        int align = shape_alignment(g->shape);
        uint32_t addr = wasm_add_data(ctx, NULL, (size_t)sz, (uint32_t)(align < 4 ? 4 : align));
        if (g->initial != NULL && g->initial->kind == EXPRESSION_INT) {
            int64_t val = g->initial->int_literal.value;
            size_t off = (size_t)(addr - WASM_DATA_BASE);
            size_t n = (size_t)(sz > 8 ? 8 : sz);
            memcpy(ctx->data.data + off, &val, n);
        }
        ctx->globals[ctx->global_count++] = (WasmGlobalSlot){g, addr};
    }
}

static const Function *collect_functions(WasmContext *ctx, const Program *program, uint32_t *main_idx) {
    ctx->funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx->funcs);
    const Function *main_fn = NULL;
    uint32_t next_fn = WASM_FN_USER_BASE;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if (!fn->is_used && !fn->is_exported) {
            continue;
        }
        if (fn->body == NULL || wasm_skip_builtin(fn)) {
            continue;
        }
        uint32_t idx = next_fn++;
        ctx->funcs[ctx->func_count++] = (WasmFuncSlot){fn, idx, 0};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            *main_idx = idx;
        }
    }
    return main_fn;
}

TextBuffer emit_wasm_program(const Program *program) {
    mark_used_functions((Program *)program);
    WasmContext ctx = {.program = program};
    collect_globals(&ctx, program);

    uint32_t main_idx = 0;
    const Function *main_fn = collect_functions(&ctx, program, &main_idx);

    TextBuffer type_sec = {0};
    wasm_emit_type_section(&ctx, main_fn != NULL, &type_sec);

    TextBuffer import_sec = {0};
    wasm_emit_import_section(&import_sec);

    uint32_t start_type = (uint32_t)(WASM_FN_USER_BASE + ctx.func_count);
    uint32_t defined_count = (uint32_t)(WASM_FN_USER_BASE - WASM_FN_WRITE) +
                             (uint32_t)ctx.func_count + (main_fn != NULL ? 1u : 0u);
    TextBuffer func_sec = {0};
    wasm_u32(&func_sec, defined_count);
    for (uint32_t i = WASM_FN_WRITE; i < WASM_FN_USER_BASE; i++) {
        wasm_u32(&func_sec, i);
    }
    for (int i = 0; i < ctx.func_count; i++) {
        wasm_u32(&func_sec, ctx.funcs[i].type_index);
    }
    if (main_fn != NULL) {
        wasm_u32(&func_sec, start_type);
    }

    TextBuffer code_sec = {0};
    wasm_u32(&code_sec, defined_count);
    wasm_emit_runtime_bodies(&code_sec);
    for (int i = 0; i < ctx.func_count; i++) {
        wasm_emit_user_function(&ctx, ctx.funcs[i].function, &code_sec);
    }
    if (main_fn != NULL) {
        wasm_emit_start_body(main_fn, main_idx, &code_sec);
    }

    uint32_t heap_base = (WASM_DATA_BASE + (uint32_t)ctx.data.length + 15u) & ~15u;
    uint32_t pages = (heap_base + 65535u) / 65536u + 1u;
    if (pages < 2) {
        pages = 2;
    }

    TextBuffer mem_sec = {0};
    wasm_u32(&mem_sec, 1);
    wasm_byte(&mem_sec, 0x00);
    wasm_u32(&mem_sec, pages);

    TextBuffer glob_sec = {0};
    wasm_u32(&glob_sec, 2);
    wasm_byte(&glob_sec, WASM_I32); wasm_byte(&glob_sec, 0x01);
    wasm_byte(&glob_sec, 0x41); wasm_s32(&glob_sec, WASM_STACK_TOP); wasm_byte(&glob_sec, 0x0B);
    wasm_byte(&glob_sec, WASM_I32); wasm_byte(&glob_sec, 0x01);
    wasm_byte(&glob_sec, 0x41); wasm_s32(&glob_sec, (int32_t)heap_base); wasm_byte(&glob_sec, 0x0B);

    TextBuffer exp_sec = {0};
    uint32_t exp_count = 1u + (main_fn != NULL ? 1u : 0u);
    for (int i = 0; i < ctx.func_count; i++) {
        if (ctx.funcs[i].function->is_exported) {
            exp_count++;
        }
    }
    wasm_u32(&exp_sec, exp_count);
    wasm_str(&exp_sec, "memory");
    wasm_byte(&exp_sec, 0x02);
    wasm_u32(&exp_sec, 0);
    if (main_fn != NULL) {
        wasm_str(&exp_sec, "_start");
        wasm_byte(&exp_sec, 0x00);
        wasm_u32(&exp_sec, WASM_FN_USER_BASE + (uint32_t)ctx.func_count);
    }
    for (int i = 0; i < ctx.func_count; i++) {
        if (ctx.funcs[i].function->is_exported) {
            wasm_str(&exp_sec, ctx.funcs[i].function->name);
            wasm_byte(&exp_sec, 0x00);
            wasm_u32(&exp_sec, ctx.funcs[i].func_index);
        }
    }

    TextBuffer data_sec = {0};
    if (ctx.data.length > 0) {
        wasm_u32(&data_sec, 1);
        wasm_u32(&data_sec, 0);
        wasm_byte(&data_sec, 0x41); wasm_s32(&data_sec, WASM_DATA_BASE); wasm_byte(&data_sec, 0x0B);
        wasm_u32(&data_sec, (uint32_t)ctx.data.length);
        text_append_bytes(&data_sec, ctx.data.data, ctx.data.length);
    }

    TextBuffer module = {0};
    static const uint8_t HEADER[8] = {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00};
    text_append_bytes(&module, (const char *)HEADER, 8);
    wasm_section(&module, 1, &type_sec);
    wasm_section(&module, 2, &import_sec);
    wasm_section(&module, 3, &func_sec);
    wasm_section(&module, 5, &mem_sec);
    wasm_section(&module, 6, &glob_sec);
    wasm_section(&module, 7, &exp_sec);
    wasm_section(&module, 10, &code_sec);
    if (data_sec.length > 0) {
        wasm_section(&module, 11, &data_sec);
    }

    free(type_sec.data);
    free(import_sec.data);
    free(func_sec.data);
    free(mem_sec.data);
    free(glob_sec.data);
    free(exp_sec.data);
    free(code_sec.data);
    free(data_sec.data);
    free(ctx.data.data);
    free(ctx.vars);
    free(ctx.local_types);

    if (ctx.has_error) {
        free(module.data);
        return (TextBuffer){0};
    }
    return module;
}
