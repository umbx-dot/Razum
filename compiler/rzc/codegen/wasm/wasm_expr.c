#include "codegen/wasm/wasm.h"

void wasm_emit_expr(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    switch (expr->kind) {
        case EXPRESSION_INT: {
            uint8_t wt = wasm_val_type(expr->type);
            if (wt == WASM_I64) {
                wasm_byte(code, 0x42);
                wasm_s64(code, expr->int_literal.value);
            } else if (wt == WASM_F64) {
                wasm_byte(code, 0x44);
                wasm_f64(code, (double)expr->int_literal.value);
            } else if (wt == WASM_F32) {
                wasm_byte(code, 0x43);
                wasm_f32(code, (float)expr->int_literal.value);
            } else {
                wasm_byte(code, 0x41);
                wasm_s32(code, (int32_t)expr->int_literal.value);
            }
            return;
        }
        case EXPRESSION_DOUBLE:
            if (expr->type == TYPE_FLOAT) {
                wasm_byte(code, 0x43);
                wasm_f32(code, (float)expr->double_literal);
            } else {
                wasm_byte(code, 0x44);
                wasm_f64(code, expr->double_literal);
            }
            return;
        case EXPRESSION_STRING: {
            uint32_t addr = wasm_add_cstring(ctx, expr->string.bytes, expr->string.length);
            wasm_byte(code, 0x41);
            wasm_s32(code, (int32_t)addr);
            return;
        }
        case EXPRESSION_NAME: {
            const Symbol *sym = expr->name.symbol;
            if (sym->kind == SYMBOL_GLOBAL) {
                wasm_byte(code, 0x41);
                wasm_s32(code, (int32_t)wasm_find_global_addr(ctx, sym->global));
                wasm_emit_load(code, sym->type, 0);
                return;
            }
            WasmVar *v = wasm_find_var(ctx, sym);
            if (v == NULL) {
                ctx->has_error = true;
                return;
            }
            if (v->on_stack) {
                wasm_emit_addr(ctx, code, expr);
                wasm_emit_load(code, sym->type, 0);
            } else {
                wasm_byte(code, 0x20);
                wasm_u32(code, v->local_index);
            }
            return;
        }
        case EXPRESSION_ADDRESS:
            wasm_emit_addr(ctx, code, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            wasm_emit_expr(ctx, code, expr->unary.operand);
            wasm_emit_load(code, expr->type, 0);
            return;
        case EXPRESSION_FIELD:
            if (expr->field.is_length) {
                const Shape *bs = expr->field.base->shape;
                if (bs != NULL && bs->kind == TYPE_STRING) {
                    wasm_emit_expr(ctx, code, expr->field.base);
                    wasm_byte(code, 0x10);
                    wasm_u32(code, WASM_FN_STRLEN);
                    wasm_emit_cast(code, TYPE_INT, expr->type);
                    return;
                }
                if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
                    wasm_byte(code, 0x41);
                    wasm_s32(code, bs->count);
                    wasm_emit_cast(code, TYPE_INT, expr->type);
                    return;
                }
                wasm_emit_slice(ctx, code, expr->field.base);
                uint32_t len_tmp = wasm_alloc_local(ctx, WASM_I32);
                wasm_byte(code, 0x21);
                wasm_u32(code, len_tmp);
                wasm_byte(code, 0x1A);
                wasm_byte(code, 0x20);
                wasm_u32(code, len_tmp);
                wasm_emit_cast(code, TYPE_INT, expr->type);
                return;
            }
            wasm_emit_addr(ctx, code, expr);
            wasm_emit_load(code, expr->type, 0);
            return;
        case EXPRESSION_INDEX:
            wasm_emit_addr(ctx, code, expr);
            wasm_emit_load(code, expr->type, 0);
            return;
        case EXPRESSION_UNARY:
            wasm_emit_unary_op(ctx, code, expr);
            return;
        case EXPRESSION_BINARY:
            wasm_emit_binary_op(ctx, code, expr);
            return;
        case EXPRESSION_CAST:
            wasm_emit_expr(ctx, code, expr->cast.operand);
            wasm_emit_cast(code, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF: {
            int sz = shape_size(expr->size_of);
            if (wasm_val_type(expr->type) == WASM_I64) {
                wasm_byte(code, 0x42);
                wasm_s64(code, sz);
            } else {
                wasm_byte(code, 0x41);
                wasm_s32(code, sz);
            }
            return;
        }
        case EXPRESSION_NEW: {
            int elem_size = shape_size(expr->allocation.element);
            if (expr->allocation.count != NULL) {
                wasm_emit_expr(ctx, code, expr->allocation.count);
                wasm_emit_cast(code, expr->allocation.count->type, TYPE_INT);
                wasm_byte(code, 0x41);
                wasm_s32(code, elem_size);
                wasm_byte(code, 0x6C);
            } else {
                wasm_byte(code, 0x41);
                wasm_s32(code, elem_size);
            }
            wasm_byte(code, 0x10);
            wasm_u32(code, WASM_FN_ALLOC);
            return;
        }
        case EXPRESSION_CONDITIONAL: {
            uint8_t rt = expr->type == TYPE_VOID ? WASM_VOID : wasm_val_type(expr->type);
            wasm_emit_expr(ctx, code, expr->conditional.condition);
            wasm_byte(code, 0x04);
            wasm_byte(code, rt);
            wasm_emit_expr(ctx, code, expr->conditional.when_true);
            wasm_byte(code, 0x05);
            wasm_emit_expr(ctx, code, expr->conditional.when_false);
            wasm_byte(code, 0x0B);
            return;
        }
        case EXPRESSION_CALL:
            wasm_emit_call(ctx, code, expr);
            return;
        default:
            ctx->has_error = true;
            return;
    }
}
