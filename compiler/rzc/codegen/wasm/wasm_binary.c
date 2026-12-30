#include "codegen/wasm/wasm.h"

void wasm_emit_binary_op(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    Operator op = expr->binary.operator;
    if (op == OP_AND) {
        wasm_emit_expr(ctx, code, expr->binary.left);
        wasm_byte(code, 0x04);
        wasm_byte(code, WASM_I32);
        wasm_emit_expr(ctx, code, expr->binary.right);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        wasm_byte(code, 0x0B);
        return;
    }
    if (op == OP_OR) {
        wasm_emit_expr(ctx, code, expr->binary.left);
        wasm_byte(code, 0x04);
        wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x41);
        wasm_s32(code, 1);
        wasm_byte(code, 0x05);
        wasm_emit_expr(ctx, code, expr->binary.right);
        wasm_byte(code, 0x0B);
        return;
    }
    ValueType ot = expr->binary.operation;
    uint8_t wt = wasm_val_type(ot);
    bool uns = wasm_is_unsigned_type(ot);
    if (ctx->program->optimize && (wt == WASM_I32 || wt == WASM_I64) &&
        expr->binary.right->kind == EXPRESSION_INT) {
        int64_t rval = expr->binary.right->int_literal.value;
        int max_shift = wt == WASM_I64 ? 63 : 31;
        bool is_id = ((op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR ||
                       op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) && rval == 0) ||
                     ((op == OP_MULTIPLY || op == OP_DIVIDE) && rval == 1);
        if (is_id) {
            wasm_emit_expr(ctx, code, expr->binary.left);
            wasm_emit_cast(code, expr->binary.left->type, ot);
            return;
        }
        if (rval > 1 && ((uint64_t)rval & ((uint64_t)rval - 1u)) == 0u) {
            int shift = 0;
            uint64_t tmp = (uint64_t)rval;
            while (tmp > 1u) { tmp >>= 1; shift++; }
            if (shift >= 1 && shift <= max_shift &&
                (op == OP_MULTIPLY || (uns && (op == OP_DIVIDE || op == OP_REMAINDER)))) {
                wasm_emit_expr(ctx, code, expr->binary.left);
                wasm_emit_cast(code, expr->binary.left->type, ot);
                int64_t imm = op == OP_REMAINDER ? (rval - 1) : (int64_t)shift;
                if (wt == WASM_I32) {
                    wasm_byte(code, 0x41);
                    wasm_s32(code, (int32_t)imm);
                    wasm_byte(code, op == OP_MULTIPLY ? 0x74 : op == OP_DIVIDE ? 0x76 : 0x71);
                } else {
                    wasm_byte(code, 0x42);
                    wasm_s64(code, imm);
                    wasm_byte(code, op == OP_MULTIPLY ? 0x86 : op == OP_DIVIDE ? 0x88 : 0x83);
                }
                return;
            }
        }
    }
    wasm_emit_expr(ctx, code, expr->binary.left);
    wasm_emit_cast(code, expr->binary.left->type, ot);
    wasm_emit_expr(ctx, code, expr->binary.right);
    wasm_emit_cast(code, expr->binary.right->type, ot);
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
            case OP_EQUAL: wasm_byte(code, 0x46); break;
            case OP_NOT_EQUAL: wasm_byte(code, 0x47); break;
            case OP_LESS: wasm_byte(code, uns ? 0x49 : 0x48); break;
            case OP_GREATER: wasm_byte(code, uns ? 0x4B : 0x4A); break;
            case OP_LESS_EQUAL: wasm_byte(code, uns ? 0x4D : 0x4C); break;
            case OP_GREATER_EQUAL: wasm_byte(code, uns ? 0x4F : 0x4E); break;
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
            case OP_EQUAL: wasm_byte(code, 0x51); break;
            case OP_NOT_EQUAL: wasm_byte(code, 0x52); break;
            case OP_LESS: wasm_byte(code, uns ? 0x54 : 0x53); break;
            case OP_GREATER: wasm_byte(code, uns ? 0x56 : 0x55); break;
            case OP_LESS_EQUAL: wasm_byte(code, uns ? 0x58 : 0x57); break;
            case OP_GREATER_EQUAL: wasm_byte(code, uns ? 0x5A : 0x59); break;
            default: ctx->has_error = true; break;
        }
    } else if (wt == WASM_F32) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0x92); break;
            case OP_SUBTRACT: wasm_byte(code, 0x93); break;
            case OP_MULTIPLY: wasm_byte(code, 0x94); break;
            case OP_DIVIDE: wasm_byte(code, 0x95); break;
            case OP_EQUAL: wasm_byte(code, 0x5B); break;
            case OP_NOT_EQUAL: wasm_byte(code, 0x5C); break;
            case OP_LESS: wasm_byte(code, 0x5D); break;
            case OP_GREATER: wasm_byte(code, 0x5E); break;
            case OP_LESS_EQUAL: wasm_byte(code, 0x5F); break;
            case OP_GREATER_EQUAL: wasm_byte(code, 0x60); break;
            default: ctx->has_error = true; break;
        }
    } else if (wt == WASM_F64) {
        switch (op) {
            case OP_ADD: wasm_byte(code, 0xA0); break;
            case OP_SUBTRACT: wasm_byte(code, 0xA1); break;
            case OP_MULTIPLY: wasm_byte(code, 0xA2); break;
            case OP_DIVIDE: wasm_byte(code, 0xA3); break;
            case OP_EQUAL: wasm_byte(code, 0x61); break;
            case OP_NOT_EQUAL: wasm_byte(code, 0x62); break;
            case OP_LESS: wasm_byte(code, 0x63); break;
            case OP_GREATER: wasm_byte(code, 0x64); break;
            case OP_LESS_EQUAL: wasm_byte(code, 0x65); break;
            case OP_GREATER_EQUAL: wasm_byte(code, 0x66); break;
            default: ctx->has_error = true; break;
        }
    }
}

void wasm_emit_unary_op(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    Operator op = expr->unary.operator;
    uint8_t wt = wasm_val_type(expr->type);
    if (op == OP_NOT) {
        wasm_emit_expr(ctx, code, expr->unary.operand);
        wasm_byte(code, 0x45);
        return;
    }
    if (op == OP_NEGATE) {
        if (wt == WASM_F32) {
            wasm_emit_expr(ctx, code, expr->unary.operand);
            wasm_byte(code, 0x8C);
        } else if (wt == WASM_F64) {
            wasm_emit_expr(ctx, code, expr->unary.operand);
            wasm_byte(code, 0x9A);
        } else if (wt == WASM_I64) {
            wasm_byte(code, 0x42);
            wasm_s64(code, 0);
            wasm_emit_expr(ctx, code, expr->unary.operand);
            wasm_byte(code, 0x7D);
        } else {
            wasm_byte(code, 0x41);
            wasm_s32(code, 0);
            wasm_emit_expr(ctx, code, expr->unary.operand);
            wasm_byte(code, 0x6B);
        }
        return;
    }
    if (op == OP_BIT_NOT) {
        wasm_emit_expr(ctx, code, expr->unary.operand);
        if (wt == WASM_I64) {
            wasm_byte(code, 0x42);
            wasm_s64(code, -1);
            wasm_byte(code, 0x85);
        } else {
            wasm_byte(code, 0x41);
            wasm_s32(code, -1);
            wasm_byte(code, 0x73);
        }
        return;
    }
    ctx->has_error = true;
}
