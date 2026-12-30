#include "codegen/wasm_next/wn_internal.h"

#include <string.h>

void wn_byte(TextBuffer *b, uint8_t v) {
    text_append_bytes(b, (const char *)&v, 1);
}

void wn_u32(TextBuffer *b, uint32_t v) {
    do {
        uint8_t byte = (uint8_t)(v & 0x7Fu); v >>= 7;
        if (v != 0) { byte |= 0x80u; }
        wn_byte(b, byte);
    } while (v != 0);
}

void wn_u64(TextBuffer *b, uint64_t v) {
    do {
        uint8_t byte = (uint8_t)(v & 0x7Fu); v >>= 7;
        if (v != 0) { byte |= 0x80u; }
        wn_byte(b, byte);
    } while (v != 0);
}

void wn_s32(TextBuffer *b, int32_t v) {
    bool more = true;
    while (more) {
        uint8_t byte = (uint8_t)(v & 0x7F); v >>= 7;
        if ((v == 0 && (byte & 0x40) == 0) || (v == -1 && (byte & 0x40) != 0)) { more = false; }
        else { byte |= 0x80u; }
        wn_byte(b, byte);
    }
}

void wn_s64(TextBuffer *b, int64_t v) {
    bool more = true;
    while (more) {
        uint8_t byte = (uint8_t)(v & 0x7F); v >>= 7;
        if ((v == 0 && (byte & 0x40) == 0) || (v == -1 && (byte & 0x40) != 0)) { more = false; }
        else { byte |= 0x80u; }
        wn_byte(b, byte);
    }
}

void wn_f32(TextBuffer *b, float v) {
    uint8_t raw[4];
    memcpy(raw, &v, 4);
    text_append_bytes(b, (const char *)raw, 4);
}

void wn_f64(TextBuffer *b, double v) {
    uint8_t raw[8];
    memcpy(raw, &v, 8);
    text_append_bytes(b, (const char *)raw, 8);
}

void wn_str(TextBuffer *b, const char *s) {
    size_t len = strlen(s);
    wn_u32(b, (uint32_t)len);
    text_append_bytes(b, s, len);
}

void wn_section(TextBuffer *out, uint8_t id, const TextBuffer *payload) {
    wn_byte(out, id);
    wn_u32(out, (uint32_t)payload->length);
    if (payload->length > 0) {
        text_append_bytes(out, payload->data, payload->length);
    }
}

void wn_sig(TextBuffer *s, uint32_t np, const uint8_t *p, uint32_t nr, const uint8_t *r) {
    wn_byte(s, 0x60);
    wn_u32(s, np);
    for (uint32_t i = 0; i < np; i++) {
        wn_byte(s, p[i]);
    }
    wn_u32(s, nr);
    for (uint32_t i = 0; i < nr; i++) {
        wn_byte(s, r[i]);
    }
}

uint8_t wn_ptr_t(const WnCtx *ctx) {
    return ctx->is_wasm64 ? WN_I64 : WN_I32;
}

bool wn_is_ptr_type(ValueType t) {
    return t == TYPE_POINTER || t == TYPE_STRING || t == TYPE_FUNCTION || t == TYPE_STRUCT;
}

uint8_t wn_val_t(const WnCtx *ctx, ValueType t) {
    if (t == TYPE_LONG || t == TYPE_ULONG) {
        return WN_I64;
    }
    if (wn_is_ptr_type(t)) {
        return wn_ptr_t(ctx);
    }
    if (t == TYPE_FLOAT) {
        return WN_F32;
    }
    if (t == TYPE_DOUBLE) {
        return WN_F64;
    }
    return WN_I32;
}

bool wn_is_unsigned(ValueType t) {
    return t == TYPE_BOOL || t == TYPE_CHAR || t == TYPE_BYTE ||
           t == TYPE_USHORT || t == TYPE_UINT || t == TYPE_ULONG ||
           t == TYPE_POINTER || t == TYPE_STRING || t == TYPE_FUNCTION;
}

bool wn_is_slice(const Shape *s) {
    return s != NULL && s->kind == TYPE_ARRAY && s->count < 0;
}

bool wn_is_sret(const Shape *s) {
    return s != NULL && (s->kind == TYPE_STRUCT || (s->kind == TYPE_ARRAY && s->count >= 0));
}

void wn_i32_const(TextBuffer *c, int32_t v) {
    wn_byte(c, 0x41);
    wn_s32(c, v);
}

void wn_i64_const(TextBuffer *c, int64_t v) {
    wn_byte(c, 0x42);
    wn_s64(c, v);
}

void wn_ptr_const(const WnCtx *ctx, TextBuffer *c, int64_t v) {
    if (ctx->is_wasm64) {
        wn_i64_const(c, v);
    } else {
        wn_i32_const(c, (int32_t)v);
    }
}

void wn_zero_const(TextBuffer *c, uint8_t wt) {
    if (wt == WN_I64) {
        wn_i64_const(c, 0);
    } else if (wt == WN_F32) {
        wn_byte(c, 0x43);
        wn_f32(c, 0.0f);
    } else if (wt == WN_F64) {
        wn_byte(c, 0x44);
        wn_f64(c, 0.0);
    } else {
        wn_i32_const(c, 0);
    }
}

void wn_ptr_op(const WnCtx *ctx, TextBuffer *c, uint8_t op32, uint8_t op64) {
    wn_byte(c, ctx->is_wasm64 ? op64 : op32);
}

void wn_to_ptr(const WnCtx *ctx, TextBuffer *c, ValueType from) {
    uint8_t wf = wn_val_t(ctx, from);
    uint8_t pt = wn_ptr_t(ctx);
    if (wf == WN_I32 && pt == WN_I64) {
        wn_byte(c, wn_is_unsigned(from) ? 0xAD : 0xAC);
    } else if (wf == WN_I64 && pt == WN_I32) {
        wn_byte(c, 0xA7);
    }
}

void wn_from_ptr(const WnCtx *ctx, TextBuffer *c, ValueType to) {
    uint8_t wt = wn_val_t(ctx, to);
    uint8_t pt = wn_ptr_t(ctx);
    if (pt == WN_I32 && wt == WN_I64) {
        wn_byte(c, 0xAD);
    } else if (pt == WN_I64 && wt == WN_I32) {
        wn_byte(c, 0xA7);
    }
}

void wn_memarg(const WnCtx *ctx, TextBuffer *c, uint32_t align, uint64_t offset) {
    wn_u32(c, align);
    if (ctx->is_wasm64) {
        wn_u64(c, offset);
    } else {
        wn_u32(c, (uint32_t)offset);
    }
}

void wn_call_rt(const WnCtx *ctx, TextBuffer *c, uint32_t rt_id) {
    wn_byte(c, 0x10);
    wn_u32(c, ctx->rt_base + rt_id);
}

void wn_call_imp(TextBuffer *c, uint32_t imp_id) {
    wn_byte(c, 0x10);
    wn_u32(c, imp_id);
}

void wn_get(TextBuffer *c, uint32_t idx) { wn_byte(c, 0x20); wn_u32(c, idx); }
void wn_set(TextBuffer *c, uint32_t idx) { wn_byte(c, 0x21); wn_u32(c, idx); }
void wn_tee(TextBuffer *c, uint32_t idx) { wn_byte(c, 0x22); wn_u32(c, idx); }
