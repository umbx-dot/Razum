#include "codegen/wasm/wasm.h"

static void emit_zero_mem(TextBuffer *code, uint32_t base_local, int32_t offset, int size) {
    int pos = 0;
    while (pos + 4 <= size) {
        wasm_byte(code, 0x20);
        wasm_u32(code, base_local);
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        wasm_byte(code, 0x36);
        wasm_u32(code, 2);
        wasm_u32(code, (uint32_t)(offset + pos));
        pos += 4;
    }
    while (pos < size) {
        wasm_byte(code, 0x20);
        wasm_u32(code, base_local);
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        wasm_byte(code, 0x3A);
        wasm_u32(code, 0);
        wasm_u32(code, (uint32_t)(offset + pos));
        pos++;
    }
}

void wasm_emit_init_aggregate(WasmContext *ctx, TextBuffer *code, uint32_t dst_addr_local, int32_t base_offset,
                              const Shape *shape, const Expression *init) {
    int total = shape_size(shape);
    emit_zero_mem(code, dst_addr_local, base_offset, total);
    if (init == NULL) {
        return;
    }
    if (init->kind == EXPRESSION_LIST) {
        if (shape->kind == TYPE_STRUCT) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(f->shape->kind)) {
                    wasm_emit_init_aggregate(ctx, code, dst_addr_local, base_offset + f->offset, f->shape, item);
                } else {
                    wasm_byte(code, 0x20);
                    wasm_u32(code, dst_addr_local);
                    wasm_emit_expr(ctx, code, item);
                    wasm_emit_cast(code, item->type, f->shape->kind);
                    wasm_emit_store(code, f->shape->kind, (uint32_t)(base_offset + f->offset));
                }
            }
        } else if (shape->kind == TYPE_ARRAY) {
            int esize = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(shape->element->kind)) {
                    wasm_emit_init_aggregate(ctx, code, dst_addr_local, base_offset + i * esize, shape->element, item);
                } else {
                    wasm_byte(code, 0x20);
                    wasm_u32(code, dst_addr_local);
                    wasm_emit_expr(ctx, code, item);
                    wasm_emit_cast(code, item->type, shape->element->kind);
                    wasm_emit_store(code, shape->element->kind, (uint32_t)(base_offset + i * esize));
                }
            }
        }
        return;
    }
    if (init->kind == EXPRESSION_NEW && shape->kind == TYPE_ARRAY) {
        uint32_t len_tmp = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, init->allocation.count);
        wasm_emit_cast(code, init->allocation.count->type, TYPE_INT);
        wasm_byte(code, 0x22);
        wasm_u32(code, len_tmp);
        wasm_byte(code, 0x41);
        wasm_s32(code, shape_size(init->allocation.element));
        wasm_byte(code, 0x6C);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_ALLOC);
        uint32_t ptr_tmp = wasm_alloc_local(ctx, WASM_I32);
        wasm_byte(code, 0x21);
        wasm_u32(code, ptr_tmp);
        wasm_byte(code, 0x20);
        wasm_u32(code, dst_addr_local);
        wasm_byte(code, 0x20);
        wasm_u32(code, ptr_tmp);
        wasm_emit_store(code, TYPE_POINTER, (uint32_t)base_offset);
        wasm_byte(code, 0x20);
        wasm_u32(code, dst_addr_local);
        wasm_byte(code, 0x20);
        wasm_u32(code, len_tmp);
        wasm_emit_store(code, TYPE_INT, (uint32_t)(base_offset + 8));
        return;
    }
    if (init->kind != EXPRESSION_LIST && init->kind != EXPRESSION_NEW && init->kind != EXPRESSION_STRING) {
        uint32_t src = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_addr(ctx, code, init);
        wasm_byte(code, 0x21);
        wasm_u32(code, src);
        int pos = 0;
        while (pos + 4 <= total) {
            wasm_byte(code, 0x20);
            wasm_u32(code, dst_addr_local);
            wasm_byte(code, 0x20);
            wasm_u32(code, src);
            wasm_byte(code, 0x28);
            wasm_u32(code, 2);
            wasm_u32(code, (uint32_t)pos);
            wasm_byte(code, 0x36);
            wasm_u32(code, 2);
            wasm_u32(code, (uint32_t)(base_offset + pos));
            pos += 4;
        }
        while (pos < total) {
            wasm_byte(code, 0x20);
            wasm_u32(code, dst_addr_local);
            wasm_byte(code, 0x20);
            wasm_u32(code, src);
            wasm_byte(code, 0x2D);
            wasm_u32(code, 0);
            wasm_u32(code, (uint32_t)pos);
            wasm_byte(code, 0x3A);
            wasm_u32(code, 0);
            wasm_u32(code, (uint32_t)(base_offset + pos));
            pos++;
        }
    }
}

void wasm_emit_epilogue(WasmContext *ctx, TextBuffer *code) {
    if (ctx->frame_size > 0) {
        wasm_byte(code, 0x20);
        wasm_u32(code, ctx->frame_base_local);
        wasm_byte(code, 0x41);
        wasm_s32(code, ctx->frame_size);
        wasm_byte(code, 0x6A);
        wasm_byte(code, 0x24);
        wasm_u32(code, WASM_GLOBAL_SP);
    }
}
