#include "codegen/wasm_next/wn_internal.h"

void wn_emit_load_ptr(const WnCtx *ctx, TextBuffer *c, uint64_t offset) {
    wn_byte(c, ctx->is_wasm64 ? 0x29 : 0x28);
    wn_memarg(ctx, c, ctx->is_wasm64 ? 3u : 2u, offset);
}

void wn_emit_store_ptr(const WnCtx *ctx, TextBuffer *c, uint64_t offset) {
    if (ctx->is_wasm64) {
        wn_byte(c, 0x37);
        wn_memarg(ctx, c, 3u, offset);
    } else {
        wn_byte(c, 0x36);
        wn_memarg(ctx, c, 2u, offset);
    }
}

void wn_emit_load(const WnCtx *ctx, TextBuffer *c, ValueType t, uint64_t offset) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE: wn_byte(c, 0x2D); wn_memarg(ctx, c, 0, offset); break;
        case TYPE_SBYTE: wn_byte(c, 0x2C); wn_memarg(ctx, c, 0, offset); break;
        case TYPE_SHORT: wn_byte(c, 0x2E); wn_memarg(ctx, c, 1, offset); break;
        case TYPE_USHORT: wn_byte(c, 0x2F); wn_memarg(ctx, c, 1, offset); break;
        case TYPE_LONG:
        case TYPE_ULONG: wn_byte(c, 0x29); wn_memarg(ctx, c, 3, offset); break;
        case TYPE_FLOAT: wn_byte(c, 0x2A); wn_memarg(ctx, c, 2, offset); break;
        case TYPE_DOUBLE: wn_byte(c, 0x2B); wn_memarg(ctx, c, 3, offset); break;
        case TYPE_POINTER:
        case TYPE_STRING:
        case TYPE_FUNCTION: wn_emit_load_ptr(ctx, c, offset); break;
        default: wn_byte(c, 0x28); wn_memarg(ctx, c, 2, offset); break;
    }
}

void wn_emit_store(const WnCtx *ctx, TextBuffer *c, ValueType t, uint64_t offset) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE: wn_byte(c, 0x3A); wn_memarg(ctx, c, 0, offset); break;
        case TYPE_SHORT:
        case TYPE_USHORT: wn_byte(c, 0x3B); wn_memarg(ctx, c, 1, offset); break;
        case TYPE_LONG:
        case TYPE_ULONG: wn_byte(c, 0x37); wn_memarg(ctx, c, 3, offset); break;
        case TYPE_FLOAT: wn_byte(c, 0x38); wn_memarg(ctx, c, 2, offset); break;
        case TYPE_DOUBLE: wn_byte(c, 0x39); wn_memarg(ctx, c, 3, offset); break;
        case TYPE_POINTER:
        case TYPE_STRING:
        case TYPE_FUNCTION:
            if (!ctx->is_wasm64) { wn_byte(c, 0xAD); }
            wn_byte(c, 0x37);
            wn_memarg(ctx, c, 3, offset);
            break;
        default: wn_byte(c, 0x36); wn_memarg(ctx, c, 2, offset); break;
    }
}

void wn_emit_cast(const WnCtx *ctx, TextBuffer *c, ValueType from, ValueType to) {
    if (from == to) { return; }
    uint8_t wf = wn_val_t(ctx, from);
    uint8_t wt = wn_val_t(ctx, to);
    bool fu = wn_is_unsigned(from);
    bool tu = wn_is_unsigned(to);
    if (wf == wt) {
        if (wt == WN_I32) {
            if (to == TYPE_BOOL) { wn_i32_const(c, 0); wn_byte(c, 0x47); }
            else if (to == TYPE_BYTE || to == TYPE_CHAR) { wn_i32_const(c, 255); wn_byte(c, 0x71); }
            else if (to == TYPE_SBYTE) { wn_i32_const(c, 24); wn_byte(c, 0x74); wn_i32_const(c, 24); wn_byte(c, 0x75); }
            else if (to == TYPE_USHORT) { wn_i32_const(c, 65535); wn_byte(c, 0x71); }
            else if (to == TYPE_SHORT) { wn_i32_const(c, 16); wn_byte(c, 0x74); wn_i32_const(c, 16); wn_byte(c, 0x75); }
        }
        return;
    }
    if (wf == WN_I32 && wt == WN_I64) { wn_byte(c, fu ? 0xAD : 0xAC); }
    else if (wf == WN_I64 && wt == WN_I32) {
        wn_byte(c, 0xA7);
        if (to == TYPE_BOOL || to == TYPE_BYTE || to == TYPE_CHAR || to == TYPE_SBYTE || to == TYPE_SHORT || to == TYPE_USHORT) {
            wn_emit_cast(ctx, c, TYPE_INT, to);
        }
    }
    else if (wf == WN_I32 && wt == WN_F32) { wn_byte(c, fu ? 0xB3 : 0xB2); }
    else if (wf == WN_I32 && wt == WN_F64) { wn_byte(c, fu ? 0xB8 : 0xB7); }
    else if (wf == WN_I64 && wt == WN_F32) { wn_byte(c, fu ? 0xB5 : 0xB4); }
    else if (wf == WN_I64 && wt == WN_F64) { wn_byte(c, fu ? 0xBA : 0xB9); }
    else if (wf == WN_F32 && wt == WN_I32) { wn_byte(c, tu ? 0xA9 : 0xA8); }
    else if (wf == WN_F64 && wt == WN_I32) { wn_byte(c, tu ? 0xAB : 0xAA); }
    else if (wf == WN_F32 && wt == WN_I64) { wn_byte(c, tu ? 0xAF : 0xAE); }
    else if (wf == WN_F64 && wt == WN_I64) { wn_byte(c, tu ? 0xB1 : 0xB0); }
    else if (wf == WN_F32 && wt == WN_F64) { wn_byte(c, 0xBB); }
    else if (wf == WN_F64 && wt == WN_F32) { wn_byte(c, 0xB6); }
}
