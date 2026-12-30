#include "codegen/elf64/mips64/m64_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void m64_init_rt_labels(M64Ctx *ctx) {
    ctx->rt_write = m64_new_label(ctx);
    ctx->rt_strlen = m64_new_label(ctx);
    ctx->rt_write_cstr = m64_new_label(ctx);
    ctx->rt_write_i64 = m64_new_label(ctx);
    ctx->rt_write_u64 = m64_new_label(ctx);
    ctx->rt_write_f64 = m64_new_label(ctx);
    ctx->rt_alloc = m64_new_label(ctx);
    ctx->rt_memcpy = m64_new_label(ctx);
    ctx->rt_memset = m64_new_label(ctx);
    ctx->rt_getenv = m64_new_label(ctx);
    ctx->rt_write_file = m64_new_label(ctx);
    ctx->rt_read_file = m64_new_label(ctx);
    ctx->rt_stat_kind = m64_new_label(ctx);
    ctx->rt_file_size = m64_new_label(ctx);
    ctx->rt_getwd = m64_new_label(ctx);
    ctx->rt_go_spawn = m64_new_label(ctx);
    ctx->rt_strcmp = m64_new_label(ctx);
    ctx->rt_text_copy = m64_new_label(ctx);
    ctx->rt_text_concat = m64_new_label(ctx);
    ctx->rt_find_char = m64_new_label(ctx);
    ctx->rt_find_byte = m64_new_label(ctx);
    ctx->rt_json_ascii_end = m64_new_label(ctx);
    ctx->rt_int_to_text = m64_new_label(ctx);
    ctx->rt_ulong_to_text = m64_new_label(ctx);
    ctx->rt_double_to_text = m64_new_label(ctx);
    ctx->rt_parse_int = m64_new_label(ctx);
    ctx->rt_parse_double = m64_new_label(ctx);
    ctx->rt_read_input = m64_new_label(ctx);
    ctx->rt_read_int = m64_new_label(ctx);
    ctx->rt_read_double = m64_new_label(ctx);
}

TextBuffer emit_mips64_program(const Program *program, bool little_endian, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    M64Ctx ctx = {.program = program, .le = little_endian, .is_lib = is_lib};
    m64_init_rt_labels(&ctx);

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { m64_b1(&ctx.data, 0); }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || m64_skip_builtin(fn)) {
            continue;
        }
        int lbl = m64_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (M64Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { m64_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) { m64_b1(&ctx.data, 0); }
        m64_emit_global_init(&ctx, off, g->shape, g->initial);
        ctx.globals[ctx.global_count++] = (M64Global){g, off};
    }

    if (!is_lib) {
        m64_ld(&ctx, M_A0, M_SP, 0);
        m64_daddiu(&ctx, M_A1, M_SP, 8);
        m64_daddiu(&ctx, M_T0, M_A0, 1);
        m64_r(&ctx, 0, M_T0, M_T0, 3, 0x38u);
        m64_daddu(&ctx, M_T0, M_A1, M_T0);
        m64_adr_data(&ctx, M_T1, ctx.envp_off);
        m64_sd(&ctx, M_T0, M_T1, 0);
        if (main_fn != NULL) {
            m64_jal(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) { m64_li64(&ctx, M_A0, 0); }
            else { m64_mov(&ctx, M_A0, M_V0); }
        } else {
            m64_li64(&ctx, M_A0, 0);
        }
        m64_li64(&ctx, M_V0, M64_SYS_EXIT_GROUP);
        m64_syscall(&ctx);
    }

    m64_emit_rt_core(&ctx);
    m64_emit_rt_fs(&ctx);
    m64_emit_rt_proc(&ctx);
    m64_emit_rt_text(&ctx);
    m64_emit_rt_fmt(&ctx);
    m64_emit_rt_input(&ctx);
    int *fn_ends = ctx.func_count > 0 ? malloc((size_t)ctx.func_count * sizeof *fn_ends) : NULL;
    for (int i = 0; i < ctx.func_count; i++) {
        m64_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
        fn_ends[i] = (int)ctx.code.length;
    }

    if (ctx.has_error) {
        free(fn_ends);
        m64_free_ctx(&ctx);
        return (TextBuffer){0};
    }
    if (is_lib) {
        return m64_emit_library(&ctx, object, shared_name, fn_ends);
    }
    free(fn_ends);
    return m64_emit_executable(&ctx);
}
