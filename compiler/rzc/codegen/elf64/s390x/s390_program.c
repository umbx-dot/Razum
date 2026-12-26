#include "codegen/elf64/s390x/s390_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

TextBuffer emit_s390x_program(const Program *program, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    S390Ctx ctx = {.program = program};
    ctx.rt_write = s390_new_label(&ctx);
    ctx.rt_strlen = s390_new_label(&ctx);
    ctx.rt_write_cstr = s390_new_label(&ctx);
    ctx.rt_write_i64 = s390_new_label(&ctx);
    ctx.rt_alloc = s390_new_label(&ctx);
    ctx.rt_getenv = s390_new_label(&ctx);
    ctx.rt_write_file = s390_new_label(&ctx);
    ctx.rt_read_file = s390_new_label(&ctx);
    ctx.rt_stat_kind = s390_new_label(&ctx);
    ctx.rt_file_size = s390_new_label(&ctx);
    ctx.rt_getwd = s390_new_label(&ctx);
    ctx.rt_go_spawn = s390_new_label(&ctx);

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { s390_b1(&ctx.data, 0); }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { s390_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) { s390_b1(&ctx.data, 0); }
        if (g->initial != NULL && g->initial->kind == EXPRESSION_INT) {
            s390_put_be8(ctx.data.data + off, (uint64_t)g->initial->int_literal.value);
        }
        ctx.globals[ctx.global_count++] = (S390Global){g, off};
    }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || s390_skip_builtin(fn)) { continue; }
        int lbl = s390_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (S390Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    if (!is_lib) {
        s390_rxy(&ctx.code, 0xE3, 0x04, 3, 0, 15, 0);
        s390_rre(&ctx.code, 0xB904u, 4, 3);
        s390_li64(&ctx.code, 5, 8);
        s390_rre(&ctx.code, 0xB90Cu, 4, 5);
        s390_rre(&ctx.code, 0xB908u, 4, 15);
        s390_agfi(&ctx.code, 4, 16);
        s390_larl_data(&ctx, 5, ctx.envp_off);
        s390_rxy(&ctx.code, 0xE3, 0x24, 4, 0, 5, 0);
        if (main_fn != NULL) {
            s390_rre(&ctx.code, 0xB904u, 2, 15);
            s390_agfi(&ctx.code, 2, 8);
            s390_brasl(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) {
                s390_li64(&ctx.code, 2, 0);
            }
        } else {
            s390_li64(&ctx.code, 2, 0);
        }
        s390_li64(&ctx.code, 1, 248);
        s390_be2(&ctx.code, 0x0A00u);
    }

    s390_emit_rt_core(&ctx);
    s390_emit_rt_fs(&ctx);
    s390_emit_rt_proc(&ctx);
    int *fn_ends = ctx.func_count > 0 ? malloc((size_t)ctx.func_count * sizeof *fn_ends) : NULL;
    for (int i = 0; i < ctx.func_count; i++) {
        s390_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
        fn_ends[i] = (int)ctx.code.length;
    }

    if (ctx.has_error) {
        free(fn_ends);
        free(ctx.code.data); free(ctx.rodata.data); free(ctx.data.data);
        free(ctx.fixups); free(ctx.labels); free(ctx.vars);
        return (TextBuffer){0};
    }

    while ((ctx.code.length & 1) != 0) { s390_b1(&ctx.code, 0); }


    if (is_lib) {
        return s390_emit_library(&ctx, object, shared_name, fn_ends);
    }
    free(fn_ends);
    return s390_emit_executable(&ctx);
}
