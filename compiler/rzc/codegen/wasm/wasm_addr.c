#include "codegen/wasm/wasm.h"

void wasm_emit_slice(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    if (expr->kind == EXPRESSION_INT && expr->int_literal.value == 0) {
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        return;
    }
    if (expr->shape != NULL && expr->shape->kind == TYPE_ARRAY && expr->shape->count >= 0) {
        wasm_emit_addr(ctx, code, expr);
        wasm_byte(code, 0x41);
        wasm_s32(code, expr->shape->count);
        return;
    }
    if (expr->kind == EXPRESSION_NAME) {
        WasmVar *v = wasm_find_var(ctx, expr->name.symbol);
        if (v != NULL && v->is_slice && !v->on_stack) {
            wasm_byte(code, 0x20);
            wasm_u32(code, v->local_index);
            wasm_byte(code, 0x20);
            wasm_u32(code, v->extra_index);
            return;
        }
    }
    uint32_t addr = wasm_alloc_local(ctx, WASM_I32);
    wasm_emit_addr(ctx, code, expr);
    wasm_byte(code, 0x22);
    wasm_u32(code, addr);
    wasm_emit_load(code, TYPE_POINTER, 0);
    wasm_byte(code, 0x20);
    wasm_u32(code, addr);
    wasm_emit_load(code, TYPE_INT, 8);
}

void wasm_emit_addr(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            wasm_byte(code, 0x41);
            wasm_s32(code, (int32_t)wasm_find_global_addr(ctx, sym->global));
            return;
        }
        WasmVar *v = wasm_find_var(ctx, sym);
        if (v != NULL && v->on_stack) {
            wasm_byte(code, 0x20);
            wasm_u32(code, ctx->frame_base_local);
            if (v->stack_offset != 0) {
                wasm_byte(code, 0x41);
                wasm_s32(code, v->stack_offset);
                wasm_byte(code, 0x6A);
            }
            return;
        }
        if (v != NULL && !v->on_stack && sym->kind == SYMBOL_PARAMETER && sym->type == TYPE_STRUCT) {
            wasm_byte(code, 0x20);
            wasm_u32(code, v->local_index);
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        wasm_emit_expr(ctx, code, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            wasm_emit_expr(ctx, code, expr->field.base);
        } else {
            wasm_emit_addr(ctx, code, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            wasm_byte(code, 0x41);
            wasm_s32(code, expr->field.field->offset);
            wasm_byte(code, 0x6A);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *base_shape = expr->index.base->shape;
        if (base_shape != NULL && base_shape->kind == TYPE_ARRAY && base_shape->count >= 0) {
            wasm_emit_addr(ctx, code, expr->index.base);
        } else if (base_shape != NULL && base_shape->kind == TYPE_ARRAY) {
            wasm_emit_slice(ctx, code, expr->index.base);
            wasm_byte(code, 0x1A);
        } else {
            wasm_emit_expr(ctx, code, expr->index.base);
        }
        int elem_size = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        wasm_emit_expr(ctx, code, expr->index.index);
        wasm_emit_cast(code, expr->index.index->type, TYPE_INT);
        if (elem_size != 1) {
            wasm_byte(code, 0x41);
            wasm_s32(code, elem_size);
            wasm_byte(code, 0x6C);
        }
        wasm_byte(code, 0x6A);
        return;
    }
    ctx->has_error = true;
}
