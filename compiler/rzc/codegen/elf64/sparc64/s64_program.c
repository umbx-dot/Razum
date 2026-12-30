#include "codegen/elf64/sparc64/s64_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void s64_init_rt_labels(S64Ctx *ctx) {
    ctx->rt_write = s64_new_label(ctx);
    ctx->rt_strlen = s64_new_label(ctx);
    ctx->rt_write_cstr = s64_new_label(ctx);
    ctx->rt_write_i64 = s64_new_label(ctx);
    ctx->rt_write_u64 = s64_new_label(ctx);
    ctx->rt_write_f64 = s64_new_label(ctx);
    ctx->rt_alloc = s64_new_label(ctx);
    ctx->rt_memcpy = s64_new_label(ctx);
    ctx->rt_memset = s64_new_label(ctx);
    ctx->rt_getenv = s64_new_label(ctx);
    ctx->rt_write_file = s64_new_label(ctx);
    ctx->rt_read_file = s64_new_label(ctx);
    ctx->rt_stat_kind = s64_new_label(ctx);
    ctx->rt_file_size = s64_new_label(ctx);
    ctx->rt_getwd = s64_new_label(ctx);
    ctx->rt_go_spawn = s64_new_label(ctx);
    ctx->rt_strcmp = s64_new_label(ctx);
    ctx->rt_text_copy = s64_new_label(ctx);
    ctx->rt_text_concat = s64_new_label(ctx);
    ctx->rt_find_char = s64_new_label(ctx);
    ctx->rt_find_byte = s64_new_label(ctx);
    ctx->rt_json_ascii_end = s64_new_label(ctx);
    ctx->rt_int_to_text = s64_new_label(ctx);
    ctx->rt_ulong_to_text = s64_new_label(ctx);
    ctx->rt_double_to_text = s64_new_label(ctx);
    ctx->rt_parse_int = s64_new_label(ctx);
    ctx->rt_parse_double = s64_new_label(ctx);
    ctx->rt_read_input = s64_new_label(ctx);
    ctx->rt_read_int = s64_new_label(ctx);
    ctx->rt_read_double = s64_new_label(ctx);
}

TextBuffer emit_sparc64_program(const Program *program, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    S64Ctx ctx = {.program = program, .is_lib = is_lib};
    s64_init_rt_labels(&ctx);

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { s64_b1(&ctx.data, 0); }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || s64_skip_builtin(fn)) {
            continue;
        }
        int lbl = s64_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (S64Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { s64_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) { s64_b1(&ctx.data, 0); }
        s64_emit_global_init(&ctx, off, g->shape, g->initial);
        ctx.globals[ctx.global_count++] = (S64Global){g, off};
    }

    if (!is_lib) {
        s64_ldx(&ctx, S_O0, S_SP, S64_BIAS + 128);
        s64_sp_addr(&ctx, S_O1, 136);
        s64_alu_i(&ctx, 0x00u, S_G2, S_O0, 1);
        s64_sh_i(&ctx, 0x25u, S_G2, S_G2, 3);
        s64_alu_r(&ctx, 0x00u, S_G2, S_O1, S_G2);
        s64_adr_data(&ctx, S_G3, ctx.envp_off);
        s64_stx(&ctx, S_G2, S_G3, 0);
        if (main_fn != NULL) {
            s64_call(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) { s64_li64(&ctx, S_O0, 0); }
        } else {
            s64_li64(&ctx, S_O0, 0);
        }
        s64_li64(&ctx, S_G1, S64_SYS_EXIT_GROUP);
        s64_syscall(&ctx);
    }

    s64_emit_rt_core(&ctx);
    s64_emit_rt_fs(&ctx);
    s64_emit_rt_proc(&ctx);
    s64_emit_rt_text(&ctx);
    s64_emit_rt_fmt(&ctx);
    s64_emit_rt_input(&ctx);
    int *fn_ends = ctx.func_count > 0 ? malloc((size_t)ctx.func_count * sizeof *fn_ends) : NULL;
    for (int i = 0; i < ctx.func_count; i++) {
        s64_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
        fn_ends[i] = (int)ctx.code.length;
    }

    if (ctx.has_error) {
        free(fn_ends);
        s64_free_ctx(&ctx);
        return (TextBuffer){0};
    }
    if (is_lib) {
        return s64_emit_library(&ctx, object, shared_name, fn_ends);
    }
    free(fn_ends);
    return s64_emit_executable(&ctx);
}
