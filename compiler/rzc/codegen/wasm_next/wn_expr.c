#include "codegen/wasm_next/wn_internal.h"

static void emit_new_expr(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    int esize = shape_size(expr->allocation.element);
    if (esize < 1) { esize = 1; }
    if (expr->allocation.count != NULL) {
        wn_emit_expr(ctx, c, expr->allocation.count);
        wn_to_ptr(ctx, c, expr->allocation.count->type);
        if (esize != 1) {
            wn_ptr_const(ctx, c, esize);
            wn_ptr_op(ctx, c, 0x6C, 0x7E);
        }
        wn_call_rt(ctx, c, WN_RT_ALLOC);
        return;
    }
    if (expr->allocation.stack_symbol != NULL) {
        WnVar *sv = wn_find_var(ctx, expr->allocation.stack_symbol);
        if (sv != NULL && sv->on_stack) {
            uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
            wn_get(c, ctx->frame_base_local);
            if (sv->stack_offset != 0) {
                wn_ptr_const(ctx, c, sv->stack_offset);
                wn_ptr_op(ctx, c, 0x6A, 0x7C);
            }
            wn_tee(c, pl);
            wn_emit_zero_bytes(ctx, c, pl, esize);
            wn_get(c, pl);
            return;
        }
    }
    wn_ptr_const(ctx, c, esize);
    wn_call_rt(ctx, c, WN_RT_ALLOC);
}

static void emit_field_expr(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr->field.is_length) {
        const Shape *bs = expr->field.base->shape;
        if (bs != NULL && bs->kind == TYPE_STRING) {
            wn_emit_expr(ctx, c, expr->field.base);
            wn_call_rt(ctx, c, WN_RT_STRLEN);
            wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
            return;
        }
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            wn_i64_const(c, bs->count);
            wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
            return;
        }
        wn_emit_slice(ctx, c, expr->field.base);
        uint32_t len_l = wn_alloc_local(ctx, WN_I64);
        wn_set(c, len_l);
        wn_byte(c, 0x1A);
        wn_get(c, len_l);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return;
    }
    if (wn_is_sret(expr->shape)) {
        wn_emit_addr(ctx, c, expr);
        return;
    }
    wn_emit_addr(ctx, c, expr);
    wn_emit_load(ctx, c, expr->type, 0);
}

void wn_emit_expr(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr == NULL) {
        wn_i32_const(c, 0);
        return;
    }
    switch (expr->kind) {
        case EXPRESSION_INT: {
            uint8_t wt = wn_val_t(ctx, expr->type);
            if (wt == WN_I64) { wn_i64_const(c, expr->int_literal.value); }
            else if (wt == WN_F64) { wn_byte(c, 0x44); wn_f64(c, (double)expr->int_literal.value); }
            else if (wt == WN_F32) { wn_byte(c, 0x43); wn_f32(c, (float)expr->int_literal.value); }
            else { wn_i32_const(c, (int32_t)expr->int_literal.value); }
            return;
        }
        case EXPRESSION_DOUBLE:
            if (expr->type == TYPE_FLOAT) { wn_byte(c, 0x43); wn_f32(c, (float)expr->double_literal); }
            else { wn_byte(c, 0x44); wn_f64(c, expr->double_literal); }
            return;
        case EXPRESSION_STRING:
            wn_ptr_const(ctx, c, (int64_t)wn_add_cstr(ctx, expr->string.bytes, expr->string.length));
            return;
        case EXPRESSION_TYPE_ASSERT:
            return;
        case EXPRESSION_FUNCTION:
            wn_ptr_const(ctx, c, (int64_t)wn_find_table_index(ctx, expr->function_value));
            return;
        case EXPRESSION_NAME: {
            const Symbol *sym = expr->name.symbol;
            if (sym->kind == SYMBOL_GLOBAL) {
                uint32_t ga = wn_find_global_addr(ctx, sym->global);
                if (wn_is_sret(sym->shape)) { wn_ptr_const(ctx, c, (int64_t)ga); return; }
                wn_ptr_const(ctx, c, (int64_t)ga);
                wn_emit_load(ctx, c, sym->type, 0);
                return;
            }
            WnVar *v = wn_find_var(ctx, sym);
            if (v == NULL) { wn_zero_const(c, wn_val_t(ctx, expr->type)); return; }
            if (wn_is_sret(sym->shape)) { wn_emit_addr(ctx, c, expr); return; }
            if (v->on_stack) {
                wn_emit_addr(ctx, c, expr);
                wn_emit_load(ctx, c, sym->type, 0);
            } else {
                wn_get(c, v->local_index);
            }
            return;
        }
        case EXPRESSION_ADDRESS:
            wn_emit_addr(ctx, c, expr->unary.operand);
            return;
        case EXPRESSION_DEREF:
            wn_emit_expr(ctx, c, expr->unary.operand);
            if (!wn_is_sret(expr->shape)) { wn_emit_load(ctx, c, expr->type, 0); }
            return;
        case EXPRESSION_FIELD:
            emit_field_expr(ctx, c, expr);
            return;
        case EXPRESSION_INDEX:
            wn_emit_addr(ctx, c, expr);
            if (!wn_is_sret(expr->shape)) { wn_emit_load(ctx, c, expr->type, 0); }
            return;
        case EXPRESSION_UNARY:
            wn_emit_unary(ctx, c, expr);
            return;
        case EXPRESSION_BINARY:
            wn_emit_binary(ctx, c, expr);
            return;
        case EXPRESSION_CAST:
            wn_emit_expr(ctx, c, expr->cast.operand);
            wn_emit_cast(ctx, c, expr->cast.operand->type, expr->type);
            return;
        case EXPRESSION_SIZEOF: {
            int sz = shape_size(expr->size_of);
            if (wn_val_t(ctx, expr->type) == WN_I64) { wn_i64_const(c, sz); }
            else { wn_i32_const(c, sz); }
            return;
        }
        case EXPRESSION_NEW:
            emit_new_expr(ctx, c, expr);
            return;
        case EXPRESSION_LIST: {
            int32_t tmp = wn_alloc_sret_tmp(ctx, shape_size(expr->shape));
            wn_emit_init_agg(ctx, c, ctx->frame_base_local, tmp, expr->shape, expr);
            wn_get(c, ctx->frame_base_local);
            if (tmp != 0) { wn_ptr_const(ctx, c, tmp); wn_ptr_op(ctx, c, 0x6A, 0x7C); }
            return;
        }
        case EXPRESSION_CONDITIONAL: {
            uint8_t rt = expr->type == TYPE_VOID ? WN_VOID : wn_val_t(ctx, expr->type);
            wn_emit_expr(ctx, c, expr->conditional.condition);
            if (wn_val_t(ctx, expr->conditional.condition->type) == WN_I64) {
                wn_i64_const(c, 0); wn_byte(c, 0x52);
            }
            wn_byte(c, 0x04); wn_byte(c, rt);
            wn_emit_expr(ctx, c, expr->conditional.when_true);
            wn_byte(c, 0x05);
            wn_emit_expr(ctx, c, expr->conditional.when_false);
            wn_byte(c, 0x0B);
            return;
        }
        case EXPRESSION_CALL:
            if (wn_is_sret(expr->shape)) {
                int32_t tmp = wn_alloc_sret_tmp(ctx, shape_size(expr->shape));
                wn_emit_call_into(ctx, c, expr, tmp, false);
                wn_get(c, ctx->frame_base_local);
                if (tmp != 0) { wn_ptr_const(ctx, c, tmp); wn_ptr_op(ctx, c, 0x6A, 0x7C); }
                return;
            }
            wn_emit_call(ctx, c, expr);
            return;
    }
}
