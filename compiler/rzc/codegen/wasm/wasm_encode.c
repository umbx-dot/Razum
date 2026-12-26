#include "codegen/wasm/wasm.h"

#include <stdlib.h>
#include <string.h>

void wasm_byte(TextBuffer *buf, uint8_t b) {
    text_append_bytes(buf, (const char *)&b, 1);
}

void wasm_u32(TextBuffer *buf, uint32_t v) {
    do {
        uint8_t b = (uint8_t)(v & 0x7Fu);
        v >>= 7;
        if (v != 0) {
            b |= 0x80u;
        }
        wasm_byte(buf, b);
    } while (v != 0);
}

void wasm_s32(TextBuffer *buf, int32_t v) {
    bool more = true;
    while (more) {
        uint8_t b = (uint8_t)(v & 0x7F);
        v >>= 7;
        if ((v == 0 && (b & 0x40) == 0) || (v == -1 && (b & 0x40) != 0)) {
            more = false;
        } else {
            b |= 0x80u;
        }
        wasm_byte(buf, b);
    }
}

void wasm_s64(TextBuffer *buf, int64_t v) {
    bool more = true;
    while (more) {
        uint8_t b = (uint8_t)(v & 0x7F);
        v >>= 7;
        if ((v == 0 && (b & 0x40) == 0) || (v == -1 && (b & 0x40) != 0)) {
            more = false;
        } else {
            b |= 0x80u;
        }
        wasm_byte(buf, b);
    }
}

void wasm_f32(TextBuffer *buf, float v) {
    uint8_t bytes[4];
    memcpy(bytes, &v, 4);
    text_append_bytes(buf, (const char *)bytes, 4);
}

void wasm_f64(TextBuffer *buf, double v) {
    uint8_t bytes[8];
    memcpy(bytes, &v, 8);
    text_append_bytes(buf, (const char *)bytes, 8);
}

void wasm_str(TextBuffer *buf, const char *s) {
    size_t len = strlen(s);
    wasm_u32(buf, (uint32_t)len);
    text_append_bytes(buf, s, len);
}

void wasm_section(TextBuffer *out, uint8_t id, const TextBuffer *payload) {
    wasm_byte(out, id);
    wasm_u32(out, (uint32_t)payload->length);
    text_append_bytes(out, payload->data, payload->length);
}

uint8_t wasm_val_type(ValueType t) {
    if (t == TYPE_LONG || t == TYPE_ULONG) {
        return WASM_I64;
    }
    if (t == TYPE_FLOAT) {
        return WASM_F32;
    }
    if (t == TYPE_DOUBLE) {
        return WASM_F64;
    }
    return WASM_I32;
}

bool wasm_is_unsigned_type(ValueType t) {
    return t == TYPE_BOOL || t == TYPE_CHAR || t == TYPE_BYTE ||
           t == TYPE_USHORT || t == TYPE_UINT || t == TYPE_ULONG ||
           t == TYPE_POINTER || t == TYPE_STRING || t == TYPE_FUNCTION;
}

bool wasm_is_slice_shape(const Shape *s) {
    return s != NULL && s->kind == TYPE_ARRAY && s->count < 0;
}

uint32_t wasm_add_data(WasmContext *ctx, const void *bytes, size_t len, uint32_t align) {
    if (align > 1) {
        while ((ctx->data.length & (align - 1)) != 0) {
            wasm_byte(&ctx->data, 0);
        }
    }
    uint32_t addr = WASM_DATA_BASE + (uint32_t)ctx->data.length;
    if (bytes != NULL && len > 0) {
        text_append_bytes(&ctx->data, (const char *)bytes, len);
    } else {
        for (size_t i = 0; i < len; i++) {
            wasm_byte(&ctx->data, 0);
        }
    }
    return addr;
}

uint32_t wasm_add_cstring(WasmContext *ctx, const char *bytes, size_t len) {
    uint32_t addr = WASM_DATA_BASE + (uint32_t)ctx->data.length;
    if (len > 0) {
        text_append_bytes(&ctx->data, bytes, len);
    }
    wasm_byte(&ctx->data, 0);
    return addr;
}

uint32_t wasm_alloc_local(WasmContext *ctx, uint8_t val_type) {
    if (ctx->local_count == ctx->local_cap) {
        ctx->local_cap = ctx->local_cap == 0 ? 32 : ctx->local_cap * 2;
        ctx->local_types = realloc(ctx->local_types, (size_t)ctx->local_cap);
    }
    uint32_t idx = (uint32_t)(ctx->param_slot_count + ctx->local_count);
    ctx->local_types[ctx->local_count++] = val_type;
    return idx;
}

void wasm_add_var(WasmContext *ctx, WasmVar var) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = var;
}

WasmVar *wasm_find_var(WasmContext *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int wasm_find_func_index(const WasmContext *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return (int)ctx->funcs[i].func_index;
        }
    }
    return -1;
}

uint32_t wasm_find_global_addr(const WasmContext *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].address;
        }
    }
    return WASM_DATA_BASE;
}

void wasm_emit_func_body(TextBuffer *code_sec, const uint8_t *locals, int local_count, const TextBuffer *instrs) {
    TextBuffer body = {0};
    wasm_u32(&body, (uint32_t)local_count);
    for (int i = 0; i < local_count; i++) {
        wasm_u32(&body, 1);
        wasm_byte(&body, locals[i]);
    }
    text_append_bytes(&body, instrs->data, instrs->length);
    wasm_byte(&body, 0x0B);
    wasm_u32(code_sec, (uint32_t)body.length);
    text_append_bytes(code_sec, body.data, body.length);
    free(body.data);
}
