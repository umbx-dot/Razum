#include "codegen/wasm_next/wn_internal.h"

static void emit_compound_op(const WnCtx *ctx, TextBuffer *c, Operator op, ValueType t) {
    uint8_t wt = wn_val_t(ctx, t);
    bool uns = wn_is_unsigned(t);
    if (wt == WN_I32) {
        switch (op) {
            case OP_ADD: wn_byte(c, 0x6A); break; case OP_SUBTRACT: wn_byte(c, 0x6B); break;
            case OP_MULTIPLY: wn_byte(c, 0x6C); break; case OP_DIVIDE: wn_byte(c, uns ? 0x6E : 0x6D); break;
            case OP_REMAINDER: wn_byte(c, uns ? 0x70 : 0x6F); break; case OP_BIT_AND: wn_byte(c, 0x71); break;
            case OP_BIT_OR: wn_byte(c, 0x72); break; case OP_BIT_XOR: wn_byte(c, 0x73); break;
            case OP_SHIFT_LEFT: wn_byte(c, 0x74); break; case OP_SHIFT_RIGHT: wn_byte(c, uns ? 0x76 : 0x75); break;
            default: break;
        }
    } else if (wt == WN_I64) {
        switch (op) {
            case OP_ADD: wn_byte(c, 0x7C); break; case OP_SUBTRACT: wn_byte(c, 0x7D); break;
            case OP_MULTIPLY: wn_byte(c, 0x7E); break; case OP_DIVIDE: wn_byte(c, uns ? 0x80 : 0x7F); break;
            case OP_REMAINDER: wn_byte(c, uns ? 0x82 : 0x81); break; case OP_BIT_AND: wn_byte(c, 0x83); break;
            case OP_BIT_OR: wn_byte(c, 0x84); break; case OP_BIT_XOR: wn_byte(c, 0x85); break;
            case OP_SHIFT_LEFT: wn_byte(c, 0x86); break; case OP_SHIFT_RIGHT: wn_byte(c, uns ? 0x88 : 0x87); break;
            default: break;
        }
    } else if (wt == WN_F32) {
        switch (op) {
            case OP_ADD: wn_byte(c, 0x92); break; case OP_SUBTRACT: wn_byte(c, 0x93); break;
            case OP_MULTIPLY: wn_byte(c, 0x94); break; case OP_DIVIDE: wn_byte(c, 0x95); break;
            default: break;
        }
    } else {
        switch (op) {
            case OP_ADD: wn_byte(c, 0xA0); break; case OP_SUBTRACT: wn_byte(c, 0xA1); break;
            case OP_MULTIPLY: wn_byte(c, 0xA2); break; case OP_DIVIDE: wn_byte(c, 0xA3); break;
            default: break;
        }
    }
}

void wn_emit_assign(WnCtx *ctx, TextBuffer *c, const Expression *target, Operator op, const Expression *rhs) {
    if (wn_is_slice(target->shape)) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t ll = wn_alloc_local(ctx, WN_I64);
        wn_emit_slice(ctx, c, rhs); wn_set(c, ll); wn_set(c, pl);
        if (target->kind == EXPRESSION_NAME) {
            WnVar *v = wn_find_var(ctx, target->name.symbol);
            if (v != NULL && !v->on_stack && v->is_slice) {
                wn_get(c, pl); wn_set(c, v->local_index);
                wn_get(c, ll); wn_set(c, v->extra_index);
                return;
            }
        }
        uint32_t al = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_addr(ctx, c, target); wn_tee(c, al);
        wn_get(c, pl); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_get(c, al); wn_get(c, ll); wn_emit_store(ctx, c, TYPE_LONG, 8);
        return;
    }
    if (is_aggregate(target->type)) {
        uint32_t dl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t sl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_addr(ctx, c, target); wn_set(c, dl);
        wn_emit_addr(ctx, c, rhs); wn_set(c, sl);
        wn_emit_copy_bytes(ctx, c, dl, sl, shape_size(target->shape));
        return;
    }
    if (target->kind == EXPRESSION_NAME && target->name.symbol->kind != SYMBOL_GLOBAL) {
        WnVar *v = wn_find_var(ctx, target->name.symbol);
        if (v != NULL && !v->on_stack) {
            if (op != OP_ASSIGN) { wn_get(c, v->local_index); }
            wn_emit_expr(ctx, c, rhs); wn_emit_cast(ctx, c, rhs->type, target->type);
            if (op != OP_ASSIGN) { emit_compound_op(ctx, c, op, target->type); }
            wn_set(c, v->local_index);
            return;
        }
    }
    uint32_t al = wn_alloc_local(ctx, wn_ptr_t(ctx));
    wn_emit_addr(ctx, c, target); wn_tee(c, al);
    if (op != OP_ASSIGN) { wn_get(c, al); wn_emit_load(ctx, c, target->type, 0); }
    wn_emit_expr(ctx, c, rhs); wn_emit_cast(ctx, c, rhs->type, target->type);
    if (op != OP_ASSIGN) { emit_compound_op(ctx, c, op, target->type); }
    wn_emit_store(ctx, c, target->type, 0);
}

void wn_emit_switch(WnCtx *ctx, TextBuffer *c, const Statement *stmt) {
    uint8_t wt = wn_val_t(ctx, stmt->switch_statement.value->type);
    uint32_t vl = wn_alloc_local(ctx, wt);
    wn_emit_expr(ctx, c, stmt->switch_statement.value); wn_set(c, vl);
    wn_byte(c, 0x02); wn_byte(c, WN_VOID);
    ctx->block_depth++;
    int bd = ctx->block_depth;
    ctx->loops[ctx->loop_depth++] = (WnLoop){bd, -1};
    const SwitchCase *def = NULL;
    for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        if (sc->is_default) { def = sc; continue; }
        for (int v = 0; v < sc->values.count; v++) {
            const Expression *ce = LIST_AT(sc->values, Expression, v);
            wn_get(c, vl); wn_emit_expr(ctx, c, ce);
            wn_emit_cast(ctx, c, ce->type, stmt->switch_statement.value->type);
            wn_byte(c, wt == WN_I64 ? 0x51 : 0x46);
            if (v > 0) { wn_byte(c, 0x72); }
        }
        wn_byte(c, 0x04); wn_byte(c, WN_VOID); ctx->block_depth++;
        wn_emit_stmt(ctx, c, sc->body);
        wn_byte(c, 0x0C); wn_u32(c, (uint32_t)(ctx->block_depth - bd));
        wn_byte(c, 0x0B); ctx->block_depth--;
    }
    if (def != NULL) { wn_emit_stmt(ctx, c, def->body); }
    ctx->loop_depth--;
    wn_byte(c, 0x0B); ctx->block_depth--;
}
