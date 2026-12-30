#include "codegen/elf64/s390x/s390_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

static void s390_init_global_value(S390Ctx *ctx, uint32_t off, const Shape *shape, const Expression *init) {
    if (init == NULL) { return; }
    if (init->kind == EXPRESSION_LIST && shape != NULL) {
        if (shape->kind == TYPE_ARRAY) {
            int esz = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                s390_init_global_value(ctx, off + (uint32_t)(i * esz), shape->element, LIST_AT(init->list, Expression, i));
            }
        } else if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                s390_init_global_value(ctx, off + (uint32_t)f->offset, f->shape, LIST_AT(init->list, Expression, i));
            }
        }
        return;
    }
    if (init->kind == EXPRESSION_STRING) {
        if (shape != NULL && shape->kind == TYPE_ARRAY && shape->count >= 0) {
            size_t cap = (size_t)shape_size(shape);
            size_t n = init->string.length < cap ? init->string.length : cap;
            if (n > 0) { memcpy(ctx->data.data + off, init->string.bytes, n); }
            return;
        }
        uint32_t roff = s390_add_cstr(ctx, init->string.bytes, init->string.length);
        s390_add_fixup(ctx, (S390Fixup){S390_FIX_DATA_PTR_RODATA, off, roff});
        return;
    }
    if (init->kind == EXPRESSION_FUNCTION && init->function_value != NULL) {
        int lbl = s390_find_fn_label(ctx, init->function_value);
        if (lbl >= 0) {
            s390_add_fixup(ctx, (S390Fixup){S390_FIX_DATA_PTR_CODE, off, (uint32_t)lbl});
        }
        return;
    }
    if (init->kind == EXPRESSION_DOUBLE || (init->kind == EXPRESSION_INT && is_floating(shape != NULL ? shape->kind : init->type))) {
        double dv = init->kind == EXPRESSION_DOUBLE ? init->double_literal : (double)init->int_literal.value;
        ValueType vt = shape != NULL ? shape->kind : init->type;
        if (vt == TYPE_FLOAT) {
            float fv = (float)dv;
            uint32_t bits = 0;
            memcpy(&bits, &fv, 4);
            s390_put_be4(ctx->data.data + off, bits);
        } else {
            uint64_t bits = 0;
            memcpy(&bits, &dv, 8);
            s390_put_be8(ctx->data.data + off, bits);
        }
        return;
    }
    if (init->kind == EXPRESSION_UNARY && init->unary.operator == OP_NEGATE && init->unary.operand != NULL) {
        const Expression *op = init->unary.operand;
        if (op->kind == EXPRESSION_INT) {
            uint64_t v = (uint64_t)(-op->int_literal.value);
            int sz = shape != NULL ? shape_size(shape) : 8;
            if (sz == 1) { ctx->data.data[off] = (char)(uint8_t)v; }
            else if (sz == 2) { s390_put_be2(ctx->data.data + off, (uint16_t)v); }
            else if (sz == 4) { s390_put_be4(ctx->data.data + off, (uint32_t)v); }
            else { s390_put_be8(ctx->data.data + off, v); }
            return;
        }
        if (op->kind == EXPRESSION_DOUBLE) {
            double dv = -op->double_literal;
            uint64_t bits = 0;
            memcpy(&bits, &dv, 8);
            s390_put_be8(ctx->data.data + off, bits);
            return;
        }
    }
    if (init->kind == EXPRESSION_INT) {
        uint64_t v = (uint64_t)init->int_literal.value;
        int sz = shape != NULL ? shape_size(shape) : 8;
        if (sz == 1) { ctx->data.data[off] = (char)(uint8_t)v; }
        else if (sz == 2) { s390_put_be2(ctx->data.data + off, (uint16_t)v); }
        else if (sz == 4) { s390_put_be4(ctx->data.data + off, (uint32_t)v); }
        else { s390_put_be8(ctx->data.data + off, v); }
    }
}

static void s390_alloc_rt_labels(S390Ctx *ctx) {
    ctx->rt_write = s390_new_label(ctx); ctx->rt_strlen = s390_new_label(ctx);
    ctx->rt_write_cstr = s390_new_label(ctx); ctx->rt_write_i64 = s390_new_label(ctx);
    ctx->rt_write_u64 = s390_new_label(ctx); ctx->rt_write_double = s390_new_label(ctx);
    ctx->rt_alloc = s390_new_label(ctx); ctx->rt_memcpy = s390_new_label(ctx);
    ctx->rt_memset = s390_new_label(ctx); ctx->rt_getenv = s390_new_label(ctx);
    ctx->rt_write_file = s390_new_label(ctx); ctx->rt_read_file = s390_new_label(ctx);
    ctx->rt_stat_kind = s390_new_label(ctx); ctx->rt_file_size = s390_new_label(ctx);
    ctx->rt_getwd = s390_new_label(ctx); ctx->rt_go_spawn = s390_new_label(ctx);
    ctx->rt_thread_clone = s390_new_label(ctx); ctx->rt_strcmp = s390_new_label(ctx);
    ctx->rt_text_copy = s390_new_label(ctx); ctx->rt_text_concat = s390_new_label(ctx);
    ctx->rt_text_from_int = s390_new_label(ctx); ctx->rt_text_from_uint = s390_new_label(ctx);
    ctx->rt_text_from_double = s390_new_label(ctx); ctx->rt_text_parse_int = s390_new_label(ctx);
    ctx->rt_text_parse_double = s390_new_label(ctx); ctx->rt_read_line = s390_new_label(ctx);
    ctx->rt_read_int = s390_new_label(ctx); ctx->rt_read_double = s390_new_label(ctx);
    ctx->rt_find_byte = s390_new_label(ctx); ctx->rt_json_ascii_end = s390_new_label(ctx);
    ctx->rt_copy_u32 = s390_new_label(ctx); ctx->rt_fill_u32 = s390_new_label(ctx);
    ctx->rt_bounds_trap = s390_new_label(ctx);
}

TextBuffer emit_s390x_program(const Program *program, bool object, const char *shared_name) {
    bool is_shared = shared_name != NULL;
    bool is_lib = object || is_shared;
    mark_used_functions((Program *)program);
    S390Ctx ctx = {.program = program};
    s390_alloc_rt_labels(&ctx);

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

    ctx.envp_off = 0;
    for (int k = 0; k < 8; k++) { s390_b1(&ctx.data, 0); }

    ctx.globals = arena_alloc((size_t)(program->globals.count + 1) * sizeof *ctx.globals);
    for (int i = 0; i < program->globals.count; i++) {
        const GlobalVariable *g = LIST_AT(program->globals, GlobalVariable, i);
        if (!g->symbol->is_used && !g->is_exported) { continue; }
        while ((ctx.data.length & 7) != 0) { s390_b1(&ctx.data, 0); }
        uint32_t off = (uint32_t)ctx.data.length;
        int sz = shape_size(g->shape);
        if (sz < 1) { sz = 8; }
        for (int k = 0; k < sz; k++) { s390_b1(&ctx.data, 0); }
        ctx.globals[ctx.global_count++] = (S390Global){g, off};
    }
    for (int i = 0; i < ctx.global_count; i++) {
        s390_init_global_value(&ctx, ctx.globals[i].offset, ctx.globals[i].global->shape, ctx.globals[i].global->initial);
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
            if (main_fn->return_type == TYPE_VOID) { s390_li64(&ctx.code, 2, 0); }
        } else {
            s390_li64(&ctx.code, 2, 0);
        }
        s390_li64(&ctx.code, 1, 248);
        s390_be2(&ctx.code, 0x0A00u);
    }

    s390_emit_rt_core(&ctx);
    s390_emit_rt_text(&ctx);
    s390_emit_rt_text_fp(&ctx);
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
    if (is_lib) { return s390_emit_library(&ctx, object, shared_name, fn_ends); }
    free(fn_ends);
    return s390_emit_executable(&ctx);
}
