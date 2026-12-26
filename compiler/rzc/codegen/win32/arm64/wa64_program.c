#include "codegen/win32/arm64/wa64_internal.h"

static void wa64_free_ctx(WA64Ctx *ctx) {
    free(ctx->code.data);
    free(ctx->rdata.data);
    free(ctx->data.data);
    free(ctx->fixups);
    free(ctx->labels);
    free(ctx->vars);
}

TextBuffer emit_winarm64_program(const Program *program, const char *dll_name) {
    mark_used_functions((Program *)program);
    WA64Ctx ctx = {.program = program};
    ctx.rt_write = wa64_new_label(&ctx);
    ctx.rt_strlen = wa64_new_label(&ctx);
    ctx.rt_write_cstr = wa64_new_label(&ctx);
    ctx.rt_write_i64 = wa64_new_label(&ctx);
    ctx.rt_alloc = wa64_new_label(&ctx);
    ctx.rt_free = wa64_new_label(&ctx);
    ctx.rt_parse_args = wa64_new_label(&ctx);
    ctx.rt_getenv = wa64_new_label(&ctx);
    ctx.rt_getwd = wa64_new_label(&ctx);
    ctx.rt_write_file = wa64_new_label(&ctx);
    ctx.rt_read_file = wa64_new_label(&ctx);

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) {
            continue;
        }
        while ((ctx.data.length & 7) != 0) {
            wa64_b1(&ctx.data, 0);
        }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) {
            wa64_b1(&ctx.data, 0);
        }
        if (g->initial != NULL && g->initial->kind == EXPRESSION_INT) {
            wa64_put8(ctx.data.data + off, (uint64_t)g->initial->int_literal.value);
        }
        ctx.globals[ctx.global_count++] = (WA64Global){g, off};
    }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || wa64_skip_builtin(fn)) {
            continue;
        }
        int lbl = wa64_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (WA64Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    if (dll_name != NULL) {
        wa64_mov_imm(&ctx.code, 0, 1);
        wa64_b4(&ctx.code, 0xD65F03C0u);
    } else {
        wa64_b4(&ctx.code, 0xA9BF7BFDu);
        wa64_b4(&ctx.code, 0x910003FDu);
        if (main_fn != NULL) {
            if (main_fn->parameters.count == 1 && wa64_is_slice(LIST_AT(main_fn->parameters, Parameter, 0)->shape)) {
                wa64_bl(&ctx, ctx.rt_parse_args);
            } else {
                wa64_mov_imm(&ctx.code, 0, 0);
                wa64_mov_imm(&ctx.code, 1, 0);
            }
            wa64_bl(&ctx, main_label);
            if (main_fn->return_type == TYPE_VOID) {
                wa64_mov_imm(&ctx.code, 0, 0);
            }
        } else {
            wa64_mov_imm(&ctx.code, 0, 0);
        }
        wa64_call_iat(&ctx, WIN_IAT_EXIT_PROCESS);
    }

    wa64_emit_rt_io(&ctx);
    wa64_emit_rt_mem(&ctx);
    wa64_emit_rt_file(&ctx);
    for (int i = 0; i < ctx.func_count; i++) {
        wa64_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
    }

    if (ctx.has_error) {
        wa64_free_ctx(&ctx);
        return (TextBuffer){0};
    }

    uint32_t text_vsize = (uint32_t)(ctx.code.length > 0 ? ctx.code.length : 4);
    uint32_t text_fsize = wa64_align_up(text_vsize, WA64_FILE_ALIGN);
    uint32_t rdata_rva = WA64_TEXT_RVA + wa64_align_up(text_vsize, WA64_SECT_ALIGN);
    WA64IdataLayout il = wa64_build_idata(&ctx, rdata_rva, dll_name);
    uint32_t data_rva = rdata_rva + wa64_align_up((uint32_t)il.idata.length, WA64_SECT_ALIGN);
    wa64_apply_fixups(&ctx, rdata_rva, data_rva, &il);
    TextBuffer pe = wa64_write_pe(&ctx, &il, dll_name, text_vsize, text_fsize, rdata_rva);

    free(il.idata.data);
    wa64_free_ctx(&ctx);
    return pe;
}
