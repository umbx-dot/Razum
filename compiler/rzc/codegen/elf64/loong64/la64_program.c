#include "codegen/elf64/loong64/la64_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void la64_init_rt_labels(LA64Ctx *ctx) {
    ctx->rt_write = la64_new_label(ctx);
    ctx->rt_strlen = la64_new_label(ctx);
    ctx->rt_write_cstr = la64_new_label(ctx);
    ctx->rt_write_i64 = la64_new_label(ctx);
    ctx->rt_write_u64 = la64_new_label(ctx);
    ctx->rt_write_f64 = la64_new_label(ctx);
    ctx->rt_alloc = la64_new_label(ctx);
    ctx->rt_memcpy = la64_new_label(ctx);
    ctx->rt_memset = la64_new_label(ctx);
    ctx->rt_getenv = la64_new_label(ctx);
    ctx->rt_write_file = la64_new_label(ctx);
    ctx->rt_read_file = la64_new_label(ctx);
    ctx->rt_stat_kind = la64_new_label(ctx);
    ctx->rt_file_size = la64_new_label(ctx);
    ctx->rt_getwd = la64_new_label(ctx);
    ctx->rt_go_spawn = la64_new_label(ctx);
    ctx->rt_strcmp = la64_new_label(ctx);
    ctx->rt_text_copy = la64_new_label(ctx);
    ctx->rt_text_concat = la64_new_label(ctx);
    ctx->rt_find_char = la64_new_label(ctx);
    ctx->rt_find_byte = la64_new_label(ctx);
    ctx->rt_json_ascii_end = la64_new_label(ctx);
    ctx->rt_int_to_text = la64_new_label(ctx);
    ctx->rt_ulong_to_text = la64_new_label(ctx);
    ctx->rt_double_to_text = la64_new_label(ctx);
    ctx->rt_parse_int = la64_new_label(ctx);
    ctx->rt_parse_double = la64_new_label(ctx);
    ctx->rt_read_input = la64_new_label(ctx);
    ctx->rt_read_int = la64_new_label(ctx);
    ctx->rt_read_double = la64_new_label(ctx);
}

TextBuffer emit_loong64_program(const Program *program, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    LA64Ctx ctx = {.program = program};
    la64_init_rt_labels(&ctx);

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { la64_b1(&ctx.data, 0); }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || la64_skip_builtin(fn)) {
            continue;
        }
        int lbl = la64_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (LA64Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { la64_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) { la64_b1(&ctx.data, 0); }
        la64_emit_global_init(&ctx, off, g->shape, g->initial);
        ctx.globals[ctx.global_count++] = (LA64Global){g, off};
    }

    if (!is_lib) {
        la64_b4(&ctx.code, 0x28C00065u);
        la64_b4(&ctx.code, 0x02C0406Cu);
        la64_b4(&ctx.code, 0x00410CA6u);
        la64_b4(&ctx.code, 0x0010998Cu);
        la64_adr_data(&ctx, 13, ctx.envp_off);
        la64_b4(&ctx.code, 0x29C001ACu);
        if (main_fn != NULL) {
            la64_b4(&ctx.code, 0x02C02064u);
            la64_bl(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) { la64_li64(&ctx.code, 4, 0); }
        } else {
            la64_li64(&ctx.code, 4, 0);
        }
        la64_li64(&ctx.code, 11, 94);
        la64_b4(&ctx.code, 0x002B0000u);
    }

    la64_emit_rt_core(&ctx);
    la64_emit_rt_fs(&ctx);
    la64_emit_rt_proc(&ctx);
    la64_emit_rt_text(&ctx);
    la64_emit_rt_fmt(&ctx);
    la64_emit_rt_input(&ctx);
    int *fn_ends = ctx.func_count > 0 ? malloc((size_t)ctx.func_count * sizeof *fn_ends) : NULL;
    for (int i = 0; i < ctx.func_count; i++) {
        la64_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
        fn_ends[i] = (int)ctx.code.length;
    }

    if (ctx.has_error) {
        free(fn_ends);
        la64_free_ctx(&ctx);
        return (TextBuffer){0};
    }
    if (is_lib) {
        return la64_emit_library(&ctx, object, shared_name, fn_ends);
    }
    free(fn_ends);
    return la64_emit_executable(&ctx);
}
