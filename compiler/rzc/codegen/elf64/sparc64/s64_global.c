#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

static void s64_put_scalar_data(char *dst, ValueType t, uint64_t val) {
    int sz = type_info(t)->size;
    if (sz == 1) { dst[0] = (char)val; }
    else if (sz == 2) { dst[0] = (char)(val >> 8); dst[1] = (char)val; }
    else if (sz == 4) { s64_put4(dst, (uint32_t)val); }
    else { s64_put8(dst, val); }
}

void s64_emit_global_init(S64Ctx *ctx, uint32_t off, const Shape *shape, const Expression *init) {
    if (init == NULL) { return; }
    if (init->kind == EXPRESSION_INT) {
        if (is_floating(shape->kind)) {
            double d = (double)init->int_literal.value;
            if (shape->kind == TYPE_FLOAT) {
                float f = (float)d;
                uint32_t bits = 0;
                memcpy(&bits, &f, 4);
                s64_put4(ctx->data.data + off, bits);
            } else {
                uint64_t bits = 0;
                memcpy(&bits, &d, 8);
                s64_put8(ctx->data.data + off, bits);
            }
        } else {
            s64_put_scalar_data(ctx->data.data + off, shape->kind, (uint64_t)init->int_literal.value);
        }
        return;
    }
    if (init->kind == EXPRESSION_DOUBLE) {
        if (shape->kind == TYPE_FLOAT) {
            float f = (float)init->double_literal;
            uint32_t bits = 0;
            memcpy(&bits, &f, 4);
            s64_put4(ctx->data.data + off, bits);
        } else {
            uint64_t bits = 0;
            memcpy(&bits, &init->double_literal, 8);
            s64_put8(ctx->data.data + off, bits);
        }
        return;
    }
    if (init->kind == EXPRESSION_STRING) {
        uint32_t soff = s64_add_cstr(ctx, init->string.bytes, init->string.length);
        s64_add_dfixup(ctx, (S64DataFixup){S64_FIX_RODATA, off, soff});
        return;
    }
    if (init->kind == EXPRESSION_FUNCTION) {
        int lbl = s64_find_fn_label(ctx, init->function_value);
        if (lbl >= 0) { s64_add_dfixup(ctx, (S64DataFixup){S64_FIX_CODE, off, (uint32_t)lbl}); }
        return;
    }
    if (init->kind == EXPRESSION_UNARY && init->unary.operand != NULL && init->unary.operand->kind == EXPRESSION_INT) {
        int64_t v = init->unary.operand->int_literal.value;
        if (init->unary.operator == OP_NEGATE) { v = -v; }
        else if (init->unary.operator == OP_BIT_NOT) { v = ~v; }
        else if (init->unary.operator == OP_NOT) { v = !v; }
        s64_put_scalar_data(ctx->data.data + off, shape->kind, (uint64_t)v);
        return;
    }
    if (init->kind == EXPRESSION_UNARY && init->unary.operand != NULL &&
        init->unary.operand->kind == EXPRESSION_DOUBLE && init->unary.operator == OP_NEGATE) {
        double d = -init->unary.operand->double_literal;
        uint64_t bits = 0;
        memcpy(&bits, &d, 8);
        s64_put8(ctx->data.data + off, bits);
        return;
    }
    if (init->kind == EXPRESSION_CAST && init->cast.operand != NULL) {
        s64_emit_global_init(ctx, off, shape, init->cast.operand);
        return;
    }
    if (init->kind == EXPRESSION_LIST) {
        if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                s64_emit_global_init(ctx, off + (uint32_t)f->offset, f->shape, LIST_AT(init->list, Expression, i));
            }
        } else if (shape->kind == TYPE_ARRAY && shape->element != NULL) {
            int32_t esize = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                s64_emit_global_init(ctx, off + (uint32_t)(i * esize), shape->element, LIST_AT(init->list, Expression, i));
            }
        }
    }
}
