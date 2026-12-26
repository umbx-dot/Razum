#include "codegen/wasm/wasm.h"

void wasm_emit_print_value(WasmContext *ctx, TextBuffer *code, const Expression *arg, uint32_t fd) {
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)fd);
        if (owned_string(arg->shape)) {
            wasm_emit_addr(ctx, code, arg);
            wasm_emit_load(code, TYPE_POINTER, 0);
        } else {
            wasm_emit_expr(ctx, code, arg);
        }
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE_CSTR);
        return;
    }
    if (arg->type == TYPE_BOOL) {
        uint32_t t_addr = wasm_add_cstring(ctx, "true", 4);
        uint32_t f_addr = wasm_add_cstring(ctx, "false", 5);
        wasm_emit_expr(ctx, code, arg);
        wasm_byte(code, 0x04);
        wasm_byte(code, WASM_VOID);
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)fd);
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)t_addr);
        wasm_byte(code, 0x41);
        wasm_s32(code, 4);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)fd);
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)f_addr);
        wasm_byte(code, 0x41);
        wasm_s32(code, 5);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE);
        wasm_byte(code, 0x0B);
        return;
    }
    if (arg->type == TYPE_CHAR) {
        uint32_t tmp = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, arg);
        wasm_byte(code, 0x21);
        wasm_u32(code, tmp);
        wasm_byte(code, 0x41);
        wasm_s32(code, 16);
        wasm_byte(code, 0x20);
        wasm_u32(code, tmp);
        wasm_byte(code, 0x3A);
        wasm_u32(code, 0);
        wasm_u32(code, 0);
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)fd);
        wasm_byte(code, 0x41);
        wasm_s32(code, 16);
        wasm_byte(code, 0x41);
        wasm_s32(code, 1);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE);
        return;
    }
    if (is_floating(arg->type)) {
        wasm_byte(code, 0x41);
        wasm_s32(code, (int32_t)fd);
        wasm_emit_expr(ctx, code, arg);
        wasm_emit_cast(code, arg->type, TYPE_DOUBLE);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE_F64);
        return;
    }
    wasm_byte(code, 0x41);
    wasm_s32(code, (int32_t)fd);
    wasm_emit_expr(ctx, code, arg);
    if (wasm_is_unsigned_type(arg->type)) {
        wasm_emit_cast(code, arg->type, TYPE_ULONG);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE_U64);
    } else {
        wasm_emit_cast(code, arg->type, TYPE_LONG);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_WRITE_I64);
    }
}

void wasm_emit_write_lit(WasmContext *ctx, TextBuffer *code, uint32_t fd, const char *s, size_t len) {
    uint32_t addr = wasm_add_cstring(ctx, s, len);
    wasm_byte(code, 0x41);
    wasm_s32(code, (int32_t)fd);
    wasm_byte(code, 0x41);
    wasm_s32(code, (int32_t)addr);
    wasm_byte(code, 0x41);
    wasm_s32(code, (int32_t)len);
    wasm_byte(code, 0x10);
    wasm_u32(code, WASM_FN_WRITE);
}
