#include "codegen/elf64/ppc64/ppc_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void ppc_init_rt_labels(PPCCtx *ctx) {
    ctx->rt_write = ppc_new_label(ctx);
    ctx->rt_strlen = ppc_new_label(ctx);
    ctx->rt_write_cstr = ppc_new_label(ctx);
    ctx->rt_write_i64 = ppc_new_label(ctx);
    ctx->rt_write_u64 = ppc_new_label(ctx);
    ctx->rt_write_f64 = ppc_new_label(ctx);
    ctx->rt_alloc = ppc_new_label(ctx);
    ctx->rt_memcpy = ppc_new_label(ctx);
    ctx->rt_memset = ppc_new_label(ctx);
    ctx->rt_getenv = ppc_new_label(ctx);
    ctx->rt_write_file = ppc_new_label(ctx);
    ctx->rt_read_file = ppc_new_label(ctx);
    ctx->rt_stat_kind = ppc_new_label(ctx);
    ctx->rt_file_size = ppc_new_label(ctx);
    ctx->rt_getwd = ppc_new_label(ctx);
    ctx->rt_go_spawn = ppc_new_label(ctx);
    ctx->rt_strcmp = ppc_new_label(ctx);
    ctx->rt_text_copy = ppc_new_label(ctx);
    ctx->rt_text_concat = ppc_new_label(ctx);
    ctx->rt_find_char = ppc_new_label(ctx);
    ctx->rt_find_byte = ppc_new_label(ctx);
    ctx->rt_json_ascii_end = ppc_new_label(ctx);
    ctx->rt_int_to_text = ppc_new_label(ctx);
    ctx->rt_ulong_to_text = ppc_new_label(ctx);
    ctx->rt_double_to_text = ppc_new_label(ctx);
    ctx->rt_parse_int = ppc_new_label(ctx);
    ctx->rt_parse_double = ppc_new_label(ctx);
    ctx->rt_read_input = ppc_new_label(ctx);
    ctx->rt_read_int = ppc_new_label(ctx);
    ctx->rt_read_double = ppc_new_label(ctx);
}

TextBuffer emit_ppc64_program(const Program *program, bool little_endian, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    PPCCtx ctx = {.program = program, .little_endian = little_endian};
    ppc_init_rt_labels(&ctx);

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { ppc_b1(&ctx.data, 0); }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || ppc_skip_builtin(fn)) {
            continue;
        }
        int lbl = ppc_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (PPCFunc){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { ppc_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) { ppc_b1(&ctx.data, 0); }
        ppc_emit_global_init(&ctx, off, g->shape, g->initial);
        ctx.globals[ctx.global_count++] = (PPCGlobal){g, off};
    }

    if (!is_lib) {
        ppc_ld(&ctx, PPC_A2, PPC_SP, 0);
        ppc_addi(&ctx, PPC_T1, PPC_SP, 8);
        ppc_addi(&ctx, PPC_T0, PPC_A2, 1);
        ppc_emit(&ctx, (30u << 26) | (PPC_T0 << 21) | (PPC_T0 << 16) | (3u << 11) | (28u << 6) | (1u << 5) | (1u << 2));
        ppc_add(&ctx, PPC_T0, PPC_T1, PPC_T0);
        ppc_adr_data(&ctx, PPC_T1, ctx.envp_off);
        ppc_std(&ctx, PPC_T0, PPC_T1, 0);
        if (main_fn != NULL) {
            ppc_addi(&ctx, PPC_A1, PPC_SP, 8);
            ppc_mr(&ctx, PPC_A0, PPC_A2);
            ppc_bl(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) { ppc_li64(&ctx, PPC_A0, 0); }
        } else {
            ppc_li64(&ctx, PPC_A0, 0);
        }
        ppc_li64(&ctx, PPC_R0, 234);
        ppc_syscall(&ctx);
    }

    ppc_emit_rt_core(&ctx);
    ppc_emit_rt_fs(&ctx);
    ppc_emit_rt_proc(&ctx);
    ppc_emit_rt_text(&ctx);
    ppc_emit_rt_fmt(&ctx);
    ppc_emit_rt_input(&ctx);
    int *fn_ends = ctx.func_count > 0 ? malloc((size_t)ctx.func_count * sizeof *fn_ends) : NULL;
    for (int i = 0; i < ctx.func_count; i++) {
        ppc_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
        fn_ends[i] = (int)ctx.code.length;
    }

    if (ctx.has_error) {
        free(fn_ends);
        ppc_free_ctx(&ctx);
        return (TextBuffer){0};
    }
    if (is_lib) {
        return ppc_emit_library(&ctx, object, shared_name, fn_ends);
    }
    free(fn_ends);
    return ppc_emit_executable(&ctx);
}
