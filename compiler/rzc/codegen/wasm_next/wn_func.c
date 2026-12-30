#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>
#include <string.h>

void wn_emit_init_agg(WnCtx *ctx, TextBuffer *c, uint32_t base_l, int32_t off, const Shape *s, const Expression *init) {
    int32_t total = shape_size(s);
    uint32_t dst_l = wn_alloc_local(ctx, wn_ptr_t(ctx));
    wn_get(c, base_l);
    if (off != 0) { wn_ptr_const(ctx, c, off); wn_ptr_op(ctx, c, 0x6A, 0x7C); }
    wn_tee(c, dst_l);
    wn_emit_zero_bytes(ctx, c, dst_l, total);
    if (init == NULL) { return; }
    if (init->kind == EXPRESSION_LIST) {
        if (s->kind == TYPE_STRUCT && s->structure != NULL) {
            for (int i = 0; i < init->list.count && i < s->structure->fields.count; i++) {
                const Field *f = LIST_AT(s->structure->fields, Field, i);
                const Expression *it = LIST_AT(init->list, Expression, i);
                if (is_aggregate(f->shape->kind)) { wn_emit_init_agg(ctx, c, dst_l, f->offset, f->shape, it); }
                else {
                    wn_get(c, dst_l); wn_emit_expr(ctx, c, it);
                    wn_emit_cast(ctx, c, it->type, f->shape->kind);
                    wn_emit_store(ctx, c, f->shape->kind, (uint64_t)f->offset);
                }
            }
        } else if (s->kind == TYPE_ARRAY && s->element != NULL) {
            int esize = shape_size(s->element);
            if (wn_is_slice(s)) {
                uint32_t ptr_l = wn_alloc_local(ctx, wn_ptr_t(ctx));
                wn_ptr_const(ctx, c, (int64_t)init->list.count * esize);
                wn_call_rt(ctx, c, WN_RT_ALLOC); wn_set(c, ptr_l);
                for (int i = 0; i < init->list.count; i++) {
                    const Expression *it = LIST_AT(init->list, Expression, i);
                    if (is_aggregate(s->element->kind)) { wn_emit_init_agg(ctx, c, ptr_l, i * esize, s->element, it); }
                    else { wn_get(c, ptr_l); wn_emit_expr(ctx, c, it); wn_emit_cast(ctx, c, it->type, s->element->kind); wn_emit_store(ctx, c, s->element->kind, (uint64_t)(i * esize)); }
                }
                wn_get(c, dst_l); wn_get(c, ptr_l); wn_emit_store(ctx, c, TYPE_POINTER, 0);
                wn_get(c, dst_l); wn_i64_const(c, init->list.count); wn_emit_store(ctx, c, TYPE_LONG, 8);
            } else {
                for (int i = 0; i < init->list.count; i++) {
                    const Expression *it = LIST_AT(init->list, Expression, i);
                    if (is_aggregate(s->element->kind)) { wn_emit_init_agg(ctx, c, dst_l, i * esize, s->element, it); }
                    else { wn_get(c, dst_l); wn_emit_expr(ctx, c, it); wn_emit_cast(ctx, c, it->type, s->element->kind); wn_emit_store(ctx, c, s->element->kind, (uint64_t)(i * esize)); }
                }
            }
        }
        return;
    }
    if (wn_is_slice(s)) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t ll = wn_alloc_local(ctx, WN_I64);
        wn_emit_slice(ctx, c, init); wn_set(c, ll); wn_set(c, pl);
        wn_get(c, dst_l); wn_get(c, pl); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_get(c, dst_l); wn_get(c, ll); wn_emit_store(ctx, c, TYPE_LONG, 8);
        return;
    }
    uint32_t src_l = wn_alloc_local(ctx, wn_ptr_t(ctx));
    wn_emit_addr(ctx, c, init); wn_set(c, src_l);
    wn_emit_copy_bytes(ctx, c, dst_l, src_l, total);
}

void wn_emit_global_init(WnCtx *ctx, uint32_t off, const Shape *s, const Expression *init) {
    if (init == NULL) { return; }
    if (init->kind == EXPRESSION_INT) {
        int64_t v = init->int_literal.value;
        int sz = shape_size(s);
        memcpy(ctx->data.data + off, &v, (size_t)(sz > 8 ? 8 : sz));
        return;
    }
    if (init->kind == EXPRESSION_DOUBLE) {
        if (s->kind == TYPE_FLOAT) { float f = (float)init->double_literal; memcpy(ctx->data.data + off, &f, 4); }
        else { double d = init->double_literal; memcpy(ctx->data.data + off, &d, 8); }
        return;
    }
    if (init->kind == EXPRESSION_STRING) {
        uint64_t sa = (uint64_t)wn_add_cstr(ctx, init->string.bytes, init->string.length);
        memcpy(ctx->data.data + off, &sa, ctx->is_wasm64 ? 8 : 4);
        return;
    }
    if (init->kind == EXPRESSION_FUNCTION) {
        uint64_t ti = (uint64_t)wn_find_table_index(ctx, init->function_value);
        memcpy(ctx->data.data + off, &ti, ctx->is_wasm64 ? 8 : 4);
        return;
    }
    if (init->kind == EXPRESSION_CAST && init->cast.operand != NULL) { wn_emit_global_init(ctx, off, s, init->cast.operand); return; }
    if (init->kind == EXPRESSION_LIST) {
        if (s->kind == TYPE_STRUCT && s->structure != NULL) {
            for (int i = 0; i < init->list.count && i < s->structure->fields.count; i++) {
                const Field *f = LIST_AT(s->structure->fields, Field, i);
                wn_emit_global_init(ctx, off + (uint32_t)f->offset, f->shape, LIST_AT(init->list, Expression, i));
            }
        } else if (s->kind == TYPE_ARRAY && s->element != NULL) {
            int esize = shape_size(s->element);
            for (int i = 0; i < init->list.count; i++) {
                wn_emit_global_init(ctx, off + (uint32_t)(i * esize), s->element, LIST_AT(init->list, Expression, i));
            }
        }
    }
}

void wn_emit_epilogue(const WnCtx *ctx, TextBuffer *c) {
    if (ctx->frame_size > 0) {
        wn_get(c, ctx->frame_base_local);
        wn_ptr_const(ctx, c, ctx->frame_size);
        wn_ptr_op(ctx, c, 0x6A, 0x7C);
        wn_byte(c, 0x24); wn_u32(c, WN_GLOBAL_SP);
    }
}

void wn_emit_user_fn(WnCtx *ctx, const Function *fn, TextBuffer *code_sec) {
    uint8_t P = wn_ptr_t(ctx);
    ctx->cur_fn = fn; ctx->var_count = 0; ctx->local_count = 0;
    ctx->frame_size = 0; ctx->loop_depth = 0; ctx->block_depth = 0; ctx->defer_count = 0;
    bool has_sret = wn_is_sret(fn->return_shape);
    uint32_t pslot = 0;
    if (has_sret) { ctx->sret_local = pslot++; }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *pm = LIST_AT(fn->parameters, Parameter, i);
        if (wn_is_slice(pm->shape)) {
            wn_add_var(ctx, (WnVar){pm->symbol, pslot, pslot + 1, 0, P, false, true, false});
            pslot += 2;
        } else {
            bool is_ref = pm->type == TYPE_STRUCT || (pm->shape != NULL && pm->shape->kind == TYPE_ARRAY && pm->shape->count >= 0);
            wn_add_var(ctx, (WnVar){pm->symbol, pslot++, 0, 0, wn_val_t(ctx, pm->type), false, false, is_ref});
        }
    }
    ctx->param_slot_count = (int)pslot;
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        bool stack = sym->address_taken || is_aggregate(sym->type);
        if (stack) {
            int al = shape_alignment(sym->shape); if (al < 8) { al = 8; }
            ctx->frame_size = (ctx->frame_size + al - 1) & ~(al - 1);
            int32_t off = ctx->frame_size;
            ctx->frame_size += shape_size(sym->shape);
            wn_add_var(ctx, (WnVar){sym, 0, 0, off, wn_val_t(ctx, sym->type), true, wn_is_slice(sym->shape), false});
        } else {
            uint8_t wt = wn_val_t(ctx, sym->type);
            wn_add_var(ctx, (WnVar){sym, wn_alloc_local(ctx, wt), 0, 0, wt, false, false, false});
        }
    }
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *pm = LIST_AT(fn->parameters, Parameter, i);
        if (pm->symbol->address_taken && !wn_is_sret(pm->shape)) {
            WnVar *v = wn_find_var(ctx, pm->symbol);
            ctx->frame_size = (ctx->frame_size + 7) & ~7;
            v->stack_offset = ctx->frame_size;
            ctx->frame_size += shape_size(pm->shape);
            v->on_stack = true;
        }
    }
    ctx->frame_size = (ctx->frame_size + 15) & ~15;
    ctx->sret_base = ctx->frame_size;
    ctx->sret_cursor = ctx->sret_base;
    ctx->frame_size += (wn_scan_stmt_sret(fn->body) + 64 + 15) & ~15;
    ctx->sret_end = ctx->frame_size;
    TextBuffer ins = {0};
    if (ctx->frame_size > 0) {
        ctx->frame_base_local = wn_alloc_local(ctx, P);
        wn_byte(&ins, 0x23); wn_u32(&ins, WN_GLOBAL_SP);
        wn_ptr_const(ctx, &ins, ctx->frame_size);
        wn_ptr_op(ctx, &ins, 0x6B, 0x7D);
        wn_tee(&ins, ctx->frame_base_local);
        wn_byte(&ins, 0x24); wn_u32(&ins, WN_GLOBAL_SP);
        for (int i = 0; i < fn->parameters.count; i++) {
            const Parameter *pm = LIST_AT(fn->parameters, Parameter, i);
            if (pm->symbol->address_taken && !wn_is_sret(pm->shape)) {
                WnVar *v = wn_find_var(ctx, pm->symbol);
                if (v->is_slice) {
                    wn_get(&ins, ctx->frame_base_local); wn_get(&ins, v->local_index); wn_emit_store(ctx, &ins, TYPE_POINTER, (uint64_t)v->stack_offset);
                    wn_get(&ins, ctx->frame_base_local); wn_get(&ins, v->extra_index); wn_emit_store(ctx, &ins, TYPE_LONG, (uint64_t)(v->stack_offset + 8));
                } else {
                    wn_get(&ins, ctx->frame_base_local); wn_get(&ins, v->local_index); wn_emit_store(ctx, &ins, pm->type, (uint64_t)v->stack_offset);
                }
            }
        }
    }
    wn_emit_stmt(ctx, &ins, fn->body);
    wn_emit_defers(ctx, &ins);
    wn_emit_epilogue(ctx, &ins);
    if (!has_sret && fn->return_type != TYPE_VOID) {
        if (wn_is_slice(fn->return_shape)) { wn_ptr_const(ctx, &ins, 0); wn_i64_const(&ins, 0); }
        else { wn_zero_const(&ins, wn_val_t(ctx, fn->return_type)); }
    }
    wn_emit_func_body(code_sec, ctx->local_types, ctx->local_count, &ins);
    free(ins.data);
}
