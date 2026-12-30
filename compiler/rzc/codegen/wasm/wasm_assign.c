#include "codegen/wasm/wasm.h"

static void emit_compound_rhs(WasmContext *ctx, TextBuffer *code, Operator op, ValueType target_type,
                              const Expression *rhs) {
    if (op == OP_ASSIGN) {
        wasm_emit_expr(ctx, code, rhs);
        wasm_emit_cast(code, rhs->type, target_type);
        return;
    }
    uint8_t wt = wasm_val_type(target_type);
    bool uns = target_type == TYPE_BOOL || target_type == TYPE_CHAR || target_type == TYPE_BYTE ||
               target_type == TYPE_USHORT || target_type == TYPE_UINT || target_type == TYPE_ULONG;
    wasm_emit_expr(ctx, code, rhs);
    wasm_emit_cast(code, rhs->type, target_type);
    if (wt == WASM_I32) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0x6A); break;
            case OP_SUBTRACT: wasm_byte(code, 0x6B); break;
            case OP_MULTIPLY: wasm_byte(code, 0x6C); break;
            case OP_DIVIDE: wasm_byte(code, uns ? 0x6E : 0x6D); break;
            case OP_REMAINDER: wasm_byte(code, uns ? 0x70 : 0x6F); break;
            case OP_BIT_AND: wasm_byte(code, 0x71); break;
            case OP_BIT_OR: wasm_byte(code, 0x72); break;
            case OP_BIT_XOR: wasm_byte(code, 0x73); break;
            case OP_SHIFT_LEFT: wasm_byte(code, 0x74); break;
            case OP_SHIFT_RIGHT: wasm_byte(code, uns ? 0x76 : 0x75); break;
            default: ctx->has_error = true; break;
        }
    } else if (wt == WASM_I64) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0x7C); break;
            case OP_SUBTRACT: wasm_byte(code, 0x7D); break;
            case OP_MULTIPLY: wasm_byte(code, 0x7E); break;
            case OP_DIVIDE: wasm_byte(code, uns ? 0x80 : 0x7F); break;
            case OP_REMAINDER: wasm_byte(code, uns ? 0x82 : 0x81); break;
            case OP_BIT_AND: wasm_byte(code, 0x83); break;
            case OP_BIT_OR: wasm_byte(code, 0x84); break;
            case OP_BIT_XOR: wasm_byte(code, 0x85); break;
            case OP_SHIFT_LEFT: wasm_byte(code, 0x86); break;
            case OP_SHIFT_RIGHT: wasm_byte(code, uns ? 0x88 : 0x87); break;
            default: ctx->has_error = true; break;
        }
    } else if (wt == WASM_F32) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0x92); break;
            case OP_SUBTRACT: wasm_byte(code, 0x93); break;
            case OP_MULTIPLY: wasm_byte(code, 0x94); break;
            case OP_DIVIDE: wasm_byte(code, 0x95); break;
            default: ctx->has_error = true; break;
        }
    } else if (wt == WASM_F64) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0xA0); break;
            case OP_SUBTRACT: wasm_byte(code, 0xA1); break;
            case OP_MULTIPLY: wasm_byte(code, 0xA2); break;
            case OP_DIVIDE: wasm_byte(code, 0xA3); break;
            default: ctx->has_error = true; break;
        }
    }
}

void wasm_emit_assign(WasmContext *ctx, TextBuffer *code, const Expression *target, Operator op, const Expression *rhs) {
    if (is_aggregate(target->type) && op == OP_ASSIGN) {
        int total = shape_size(target->shape);
        uint32_t dst = wasm_alloc_local(ctx, WASM_I32);
        uint32_t src = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_addr(ctx, code, target);
        wasm_byte(code, 0x21);
        wasm_u32(code, dst);
        wasm_emit_addr(ctx, code, rhs);
        wasm_byte(code, 0x21);
        wasm_u32(code, src);
        int pos = 0;
        while (pos + 4 <= total) {
            wasm_byte(code, 0x20);
            wasm_u32(code, dst);
            wasm_byte(code, 0x20);
            wasm_u32(code, src);
            wasm_byte(code, 0x28);
            wasm_u32(code, 2);
            wasm_u32(code, (uint32_t)pos);
            wasm_byte(code, 0x36);
            wasm_u32(code, 2);
            wasm_u32(code, (uint32_t)pos);
            pos += 4;
        }
        while (pos < total) {
            wasm_byte(code, 0x20);
            wasm_u32(code, dst);
            wasm_byte(code, 0x20);
            wasm_u32(code, src);
            wasm_byte(code, 0x2D);
            wasm_u32(code, 0);
            wasm_u32(code, (uint32_t)pos);
            wasm_byte(code, 0x3A);
            wasm_u32(code, 0);
            wasm_u32(code, (uint32_t)pos);
            pos++;
        }
        return;
    }
    if (target->kind == EXPRESSION_NAME) {
        const Symbol *sym = target->name.symbol;
        if (sym->kind != SYMBOL_GLOBAL) {
            WasmVar *v = wasm_find_var(ctx, sym);
            if (v != NULL && !v->on_stack) {
                if (op != OP_ASSIGN) {
                    wasm_byte(code, 0x20);
                    wasm_u32(code, v->local_index);
                }
                emit_compound_rhs(ctx, code, op, sym->type, rhs);
                wasm_byte(code, 0x21);
                wasm_u32(code, v->local_index);
                return;
            }
        }
    }
    uint32_t addr = wasm_alloc_local(ctx, WASM_I32);
    wasm_emit_addr(ctx, code, target);
    wasm_byte(code, 0x22);
    wasm_u32(code, addr);
    if (op != OP_ASSIGN) {
        wasm_byte(code, 0x20);
        wasm_u32(code, addr);
        wasm_emit_load(code, target->type, 0);
    }
    emit_compound_rhs(ctx, code, op, target->type, rhs);
    wasm_emit_store(code, target->type, 0);
}

void wasm_emit_inc_dec(WasmContext *ctx, TextBuffer *code, const Expression *target, bool is_inc) {
    Expression one = {.kind = EXPRESSION_INT, .type = target->type};
    one.int_literal.value = 1;
    wasm_emit_assign(ctx, code, target, is_inc ? OP_ADD : OP_SUBTRACT, &one);
}
