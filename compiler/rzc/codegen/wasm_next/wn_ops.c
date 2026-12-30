#include "codegen/wasm_next/wn_internal.h"

void wn_emit_copy_bytes(WnCtx *ctx, TextBuffer *c, uint32_t dst_l, uint32_t src_l, int32_t size) {
    if (size <= 0) { return; }
    wn_get(c, dst_l); wn_get(c, src_l); wn_i64_const(c, size); wn_call_rt(ctx, c, WN_RT_MEMCPY);
}

void wn_emit_zero_bytes(WnCtx *ctx, TextBuffer *c, uint32_t dst_l, int32_t size) {
    if (size <= 0) { return; }
    wn_get(c, dst_l); wn_i32_const(c, 0); wn_i64_const(c, size); wn_call_rt(ctx, c, WN_RT_MEMSET);
}

void wn_emit_slice(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr == NULL || (expr->kind == EXPRESSION_INT && expr->int_literal.value == 0)) {
        wn_ptr_const(ctx, c, 0); wn_i64_const(c, 0); return;
    }
    if (expr->kind == EXPRESSION_STRING) {
        wn_ptr_const(ctx, c, (int64_t)wn_add_cstr(ctx, expr->string.bytes, expr->string.length));
        wn_i64_const(c, (int64_t)expr->string.length); return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (expr->call.is_slice || expr->call.shrinks_array) { wn_emit_slice_call(ctx, c, expr); }
        else if (expr->call.is_append) { wn_emit_append_call(ctx, c, expr); }
        else { wn_emit_call(ctx, c, expr); }
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx)), ll = wn_alloc_local(ctx, WN_I64);
        wn_emit_expr(ctx, c, expr->conditional.condition);
        if (wn_val_t(ctx, expr->conditional.condition->type) == WN_I64) { wn_i64_const(c, 0); wn_byte(c, 0x52); }
        wn_byte(c, 0x04); wn_byte(c, WN_VOID);
        wn_emit_slice(ctx, c, expr->conditional.when_true); wn_set(c, ll); wn_set(c, pl);
        wn_byte(c, 0x05);
        wn_emit_slice(ctx, c, expr->conditional.when_false); wn_set(c, ll); wn_set(c, pl);
        wn_byte(c, 0x0B); wn_get(c, pl); wn_get(c, ll); return;
    }
    if (expr->shape != NULL && expr->shape->kind == TYPE_ARRAY && expr->shape->count >= 0) {
        wn_emit_addr(ctx, c, expr); wn_i64_const(c, expr->shape->count); return;
    }
    if (expr->type == TYPE_STRING) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_expr(ctx, c, expr); wn_tee(c, pl); wn_get(c, pl); wn_call_rt(ctx, c, WN_RT_STRLEN); return;
    }
    if (expr->kind == EXPRESSION_NAME) {
        WnVar *v = wn_find_var(ctx, expr->name.symbol);
        if (v != NULL && v->is_slice && !v->on_stack) { wn_get(c, v->local_index); wn_get(c, v->extra_index); return; }
    }
    uint32_t al = wn_alloc_local(ctx, wn_ptr_t(ctx));
    wn_emit_addr(ctx, c, expr); wn_tee(c, al); wn_emit_load_ptr(ctx, c, 0);
    wn_get(c, al); wn_emit_load(ctx, c, TYPE_LONG, 8);
}

void wn_emit_addr(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            wn_ptr_const(ctx, c, (int64_t)wn_find_global_addr(ctx, sym->global));
            return;
        }
        WnVar *v = wn_find_var(ctx, sym);
        if (v != NULL && v->on_stack) {
            wn_get(c, ctx->frame_base_local);
            if (v->stack_offset != 0) {
                wn_ptr_const(ctx, c, v->stack_offset);
                wn_ptr_op(ctx, c, 0x6A, 0x7C);
            }
            return;
        }
        if (v != NULL && v->is_ref) {
            wn_get(c, v->local_index);
            return;
        }
        wn_ptr_const(ctx, c, 0);
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) { wn_emit_expr(ctx, c, expr->unary.operand); return; }
    if (expr->kind == EXPRESSION_LIST || expr->kind == EXPRESSION_CALL) {
        wn_emit_expr(ctx, c, expr);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) { wn_emit_expr(ctx, c, expr->field.base); }
        else { wn_emit_addr(ctx, c, expr->field.base); }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            wn_ptr_const(ctx, c, expr->field.field->offset);
            wn_ptr_op(ctx, c, 0x6A, 0x7C);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            wn_emit_addr(ctx, c, expr->index.base);
        } else if (bs != NULL && bs->kind == TYPE_ARRAY) {
            wn_emit_slice(ctx, c, expr->index.base);
            wn_byte(c, 0x1A);
        } else {
            wn_emit_expr(ctx, c, expr->index.base);
        }
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        wn_emit_expr(ctx, c, expr->index.index);
        wn_to_ptr(ctx, c, expr->index.index->type);
        if (esize > 1) {
            if (ctx->program->optimize && ((uint32_t)esize & ((uint32_t)esize - 1u)) == 0u) {
                int shift = 0;
                uint32_t tmp = (uint32_t)esize;
                while (tmp > 1u) { tmp >>= 1; shift++; }
                wn_ptr_const(ctx, c, shift);
                wn_ptr_op(ctx, c, 0x74, 0x86);
            } else {
                wn_ptr_const(ctx, c, esize);
                wn_ptr_op(ctx, c, 0x6C, 0x7E);
            }
        }
        wn_ptr_op(ctx, c, 0x6A, 0x7C);
        return;
    }
    wn_ptr_const(ctx, c, 0);
}

void wn_emit_binary(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        wn_emit_expr(ctx, c, expr->binary.left);
        if (wn_val_t(ctx, expr->binary.left->type) == WN_I64) { wn_i64_const(c, 0); wn_byte(c, 0x52); }
        wn_byte(c, 0x04); wn_byte(c, WN_I32);
        if (op == OP_AND) {
            wn_emit_expr(ctx, c, expr->binary.right);
            if (wn_val_t(ctx, expr->binary.right->type) == WN_I64) { wn_i64_const(c, 0); wn_byte(c, 0x52); }
            wn_byte(c, 0x05); wn_i32_const(c, 0);
        } else {
            wn_i32_const(c, 1); wn_byte(c, 0x05);
            wn_emit_expr(ctx, c, expr->binary.right);
            if (wn_val_t(ctx, expr->binary.right->type) == WN_I64) { wn_i64_const(c, 0); wn_byte(c, 0x52); }
        }
        wn_byte(c, 0x0B);
        return;
    }
    ValueType ot = expr->binary.operation;
    uint8_t wt = wn_val_t(ctx, ot);
    bool uns = wn_is_unsigned(ot);
    if (ctx->program->optimize && (wt == WN_I32 || wt == WN_I64) &&
        expr->binary.right->kind == EXPRESSION_INT) {
        int64_t rval = expr->binary.right->int_literal.value;
        int max_shift = wt == WN_I64 ? 63 : 31;
        bool is_id = ((op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR ||
                       op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) && rval == 0) ||
                     ((op == OP_MULTIPLY || op == OP_DIVIDE) && rval == 1);
        if (is_id) {
            wn_emit_expr(ctx, c, expr->binary.left);
            wn_emit_cast(ctx, c, expr->binary.left->type, ot);
            return;
        }
        if (rval > 1 && ((uint64_t)rval & ((uint64_t)rval - 1u)) == 0u) {
            int shift = 0;
            uint64_t tmp = (uint64_t)rval;
            while (tmp > 1u) { tmp >>= 1; shift++; }
            if (shift >= 1 && shift <= max_shift &&
                (op == OP_MULTIPLY || (uns && (op == OP_DIVIDE || op == OP_REMAINDER)))) {
                wn_emit_expr(ctx, c, expr->binary.left);
                wn_emit_cast(ctx, c, expr->binary.left->type, ot);
                int64_t imm = op == OP_REMAINDER ? (rval - 1) : (int64_t)shift;
                if (wt == WN_I32) {
                    wn_i32_const(c, (int32_t)imm);
                    wn_byte(c, op == OP_MULTIPLY ? 0x74 : op == OP_DIVIDE ? 0x76 : 0x71);
                } else {
                    wn_i64_const(c, imm);
                    wn_byte(c, op == OP_MULTIPLY ? 0x86 : op == OP_DIVIDE ? 0x88 : 0x83);
                }
                return;
            }
        }
    }
    wn_emit_expr(ctx, c, expr->binary.left); wn_emit_cast(ctx, c, expr->binary.left->type, ot);
    wn_emit_expr(ctx, c, expr->binary.right); wn_emit_cast(ctx, c, expr->binary.right->type, ot);
    if (wt == WN_I32 || wt == WN_I64) {
        static const uint8_t s32[] = {0x6A,0x6B,0x6C,0x6D,0x6F,0x71,0x72,0x73,0x74,0x75,0x46,0x47,0x48,0x4A,0x4C,0x4E};
        static const uint8_t u32[] = {0x6A,0x6B,0x6C,0x6E,0x70,0x71,0x72,0x73,0x74,0x76,0x46,0x47,0x49,0x4B,0x4D,0x4F};
        static const uint8_t s64[] = {0x7C,0x7D,0x7E,0x7F,0x81,0x83,0x84,0x85,0x86,0x87,0x51,0x52,0x53,0x55,0x57,0x59};
        static const uint8_t u64[] = {0x7C,0x7D,0x7E,0x80,0x82,0x83,0x84,0x85,0x86,0x88,0x51,0x52,0x54,0x56,0x58,0x5A};
        const uint8_t *t = wt == WN_I64 ? (uns ? u64 : s64) : (uns ? u32 : s32);
        switch (op) {
            case OP_ADD: wn_byte(c, t[0]); break; case OP_SUBTRACT: wn_byte(c, t[1]); break;
            case OP_MULTIPLY: wn_byte(c, t[2]); break; case OP_DIVIDE: wn_byte(c, t[3]); break;
            case OP_REMAINDER: wn_byte(c, t[4]); break; case OP_BIT_AND: wn_byte(c, t[5]); break;
            case OP_BIT_OR: wn_byte(c, t[6]); break; case OP_BIT_XOR: wn_byte(c, t[7]); break;
            case OP_SHIFT_LEFT: wn_byte(c, t[8]); break; case OP_SHIFT_RIGHT: wn_byte(c, t[9]); break;
            case OP_EQUAL: wn_byte(c, t[10]); break; case OP_NOT_EQUAL: wn_byte(c, t[11]); break;
            case OP_LESS: wn_byte(c, t[12]); break; case OP_GREATER: wn_byte(c, t[13]); break;
            case OP_LESS_EQUAL: wn_byte(c, t[14]); break; case OP_GREATER_EQUAL: wn_byte(c, t[15]); break;
            default: break;
        }
    } else if (wt == WN_F32) {
        switch (op) {
            case OP_ADD: wn_byte(c, 0x92); break; case OP_SUBTRACT: wn_byte(c, 0x93); break;
            case OP_MULTIPLY: wn_byte(c, 0x94); break; case OP_DIVIDE: wn_byte(c, 0x95); break;
            case OP_EQUAL: wn_byte(c, 0x5B); break; case OP_NOT_EQUAL: wn_byte(c, 0x5C); break;
            case OP_LESS: wn_byte(c, 0x5D); break; case OP_GREATER: wn_byte(c, 0x5E); break;
            case OP_LESS_EQUAL: wn_byte(c, 0x5F); break; case OP_GREATER_EQUAL: wn_byte(c, 0x60); break;
            default: break;
        }
    } else {
        switch (op) {
            case OP_ADD: wn_byte(c, 0xA0); break; case OP_SUBTRACT: wn_byte(c, 0xA1); break;
            case OP_MULTIPLY: wn_byte(c, 0xA2); break; case OP_DIVIDE: wn_byte(c, 0xA3); break;
            case OP_EQUAL: wn_byte(c, 0x61); break; case OP_NOT_EQUAL: wn_byte(c, 0x62); break;
            case OP_LESS: wn_byte(c, 0x63); break; case OP_GREATER: wn_byte(c, 0x64); break;
            case OP_LESS_EQUAL: wn_byte(c, 0x65); break; case OP_GREATER_EQUAL: wn_byte(c, 0x66); break;
            default: break;
        }
    }
}

void wn_emit_unary(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    Operator op = expr->unary.operator;
    uint8_t wt = wn_val_t(ctx, expr->type);
    if (op == OP_NOT) {
        wn_emit_expr(ctx, c, expr->unary.operand);
        wn_byte(c, wn_val_t(ctx, expr->unary.operand->type) == WN_I64 ? 0x50 : 0x45);
        return;
    }
    if (op == OP_NEGATE) {
        if (wt == WN_F32) { wn_emit_expr(ctx, c, expr->unary.operand); wn_byte(c, 0x8C); }
        else if (wt == WN_F64) { wn_emit_expr(ctx, c, expr->unary.operand); wn_byte(c, 0x9A); }
        else if (wt == WN_I64) { wn_i64_const(c, 0); wn_emit_expr(ctx, c, expr->unary.operand); wn_byte(c, 0x7D); }
        else { wn_i32_const(c, 0); wn_emit_expr(ctx, c, expr->unary.operand); wn_byte(c, 0x6B); }
        return;
    }
    wn_emit_expr(ctx, c, expr->unary.operand);
    if (wt == WN_I64) { wn_i64_const(c, -1); wn_byte(c, 0x85); }
    else { wn_i32_const(c, -1); wn_byte(c, 0x73); }
}
