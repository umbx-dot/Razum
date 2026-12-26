#include "codegen/win32/x86/w32_internal.h"

static void w32_free_ctx(W32Ctx *ctx) {
    free(ctx->code.data);
    free(ctx->rdata.data);
    free(ctx->data.data);
    free(ctx->fixups);
    free(ctx->labels);
    free(ctx->vars);
}

TextBuffer emit_win32_program(const Program *program, const char *dll_name) {
    mark_used_functions((Program *)program);
    W32Ctx ctx = {.program = program};
    ctx.rt_write = w32_new_label(&ctx);
    ctx.rt_strlen = w32_new_label(&ctx);
    ctx.rt_write_cstr = w32_new_label(&ctx);
    ctx.rt_write_i32 = w32_new_label(&ctx);
    ctx.rt_write_u32 = w32_new_label(&ctx);
    ctx.rt_write_f64 = w32_new_label(&ctx);
    ctx.rt_alloc = w32_new_label(&ctx);
    ctx.rt_free = w32_new_label(&ctx);
    ctx.rt_parse_args = w32_new_label(&ctx);
    ctx.rt_write_file = w32_new_label(&ctx);
    ctx.rt_read_file = w32_new_label(&ctx);
    ctx.rt_getenv = w32_new_label(&ctx);
    ctx.rt_getwd = w32_new_label(&ctx);

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) {
            continue;
        }
        while ((ctx.data.length & 7) != 0) {
            w32_b1(&ctx.data, 0);
        }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        for (int k = 0; k < sz; k++) {
            w32_b1(&ctx.data, 0);
        }
        if (g->initial != NULL && g->initial->kind == EXPRESSION_INT) {
            w32_put4(ctx.data.data + off, (uint32_t)g->initial->int_literal.value);
        }
        ctx.globals[ctx.global_count++] = (W32Global){g, off};
    }

    ctx.funcs = arena_alloc((size_t)(program->functions.count + 1) * sizeof *ctx.funcs);
    const Function *main_fn = NULL;
    int main_label = -1;
    for (int i = 0; i < program->functions.count; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        if ((!fn->is_used && !fn->is_exported) || fn->body == NULL || w32_skip_builtin(fn)) {
            continue;
        }
        int lbl = w32_new_label(&ctx);
        ctx.funcs[ctx.func_count++] = (W32Func){fn, lbl};
        if (strcmp(fn->name, "main") == 0) {
            main_fn = fn;
            main_label = lbl;
        }
    }

    if (dll_name != NULL) {
        w32_mov_reg_imm32(&ctx.code, 0, 1);
        w32_b1(&ctx.code, 0xC2); w32_b2(&ctx.code, 12);
    } else if (main_fn != NULL) {
        int32_t push_bytes = 0;
        if (main_fn->parameters.count == 1 && w32_is_slice(LIST_AT(main_fn->parameters, Parameter, 0)->shape)) {
            w32_call_label(&ctx, ctx.rt_parse_args);
            w32_b1(&ctx.code, 0x52);
            w32_b1(&ctx.code, 0x50);
            push_bytes = 8;
        } else {
            for (int i = main_fn->parameters.count - 1; i >= 0; i--) {
                const Parameter *p = LIST_AT(main_fn->parameters, Parameter, i);
                if (w32_is_slice(p->shape)) {
                    w32_b1(&ctx.code, 0x6A); w32_b1(&ctx.code, 0);
                    w32_b1(&ctx.code, 0x6A); w32_b1(&ctx.code, 0);
                    push_bytes += 8;
                } else {
                    w32_b1(&ctx.code, 0x6A); w32_b1(&ctx.code, 0);
                    push_bytes += 4;
                }
            }
        }
        w32_call_label(&ctx, main_label);
        w32_add_esp(&ctx.code, push_bytes);
        if (main_fn->return_type == TYPE_VOID) {
            w32_b1(&ctx.code, 0x6A); w32_b1(&ctx.code, 0);
        } else {
            w32_b1(&ctx.code, 0x50);
        }
        w32_call_iat(&ctx, WIN_IAT_EXIT_PROCESS);
    } else {
        w32_b1(&ctx.code, 0x6A); w32_b1(&ctx.code, 0);
        w32_call_iat(&ctx, WIN_IAT_EXIT_PROCESS);
    }

    w32_emit_rt_io(&ctx);
    w32_emit_rt_f64(&ctx);
    w32_emit_rt_mem(&ctx);
    w32_emit_rt_file(&ctx);
    for (int i = 0; i < ctx.func_count; i++) {
        w32_emit_function(&ctx, ctx.funcs[i].function, ctx.funcs[i].label);
    }

    if (ctx.has_error) {
        w32_free_ctx(&ctx);
        return (TextBuffer){0};
    }

    uint32_t text_vsize = (uint32_t)(ctx.code.length > 0 ? ctx.code.length : 1);
    uint32_t text_fsize = w32_align_up(text_vsize, W32_FILE_ALIGN);
    uint32_t rdata_rva = W32_TEXT_RVA + w32_align_up(text_vsize, W32_SECT_ALIGN);
    W32IdataLayout il = w32_build_idata(&ctx, rdata_rva, dll_name);
    uint32_t data_rva = rdata_rva + w32_align_up((uint32_t)il.idata.length, W32_SECT_ALIGN);
    w32_apply_fixups(&ctx, rdata_rva, data_rva, &il);
    TextBuffer pe = w32_write_pe(&ctx, &il, dll_name, text_vsize, text_fsize, rdata_rva);

    free(il.idata.data);
    w32_free_ctx(&ctx);
    return pe;
}
