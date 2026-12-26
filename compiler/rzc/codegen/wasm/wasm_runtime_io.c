#include "codegen/wasm/wasm.h"

#include <stdlib.h>

void wasm_emit_rt_write(TextBuffer *code_sec) {
    TextBuffer c = {0};
    wasm_byte(&c, 0x41); wasm_s32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x36); wasm_u32(&c, 2); wasm_u32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 4);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x36); wasm_u32(&c, 2); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x41); wasm_s32(&c, 8);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_FD_WRITE);
    wasm_byte(&c, 0x1A);
    wasm_emit_func_body(code_sec, NULL, 0, &c);
    free(c.data);
}

void wasm_emit_rt_strlen(TextBuffer *code_sec) {
    uint8_t locals[1] = {WASM_I32};
    TextBuffer c = {0};
    wasm_byte(&c, 0x41); wasm_s32(&c, 0);
    wasm_byte(&c, 0x21); wasm_u32(&c, 1);
    wasm_byte(&c, 0x02); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x03); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x6A);
    wasm_byte(&c, 0x2D); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x45);
    wasm_byte(&c, 0x0D); wasm_u32(&c, 1);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x6A);
    wasm_byte(&c, 0x21); wasm_u32(&c, 1);
    wasm_byte(&c, 0x0C); wasm_u32(&c, 0);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_emit_func_body(code_sec, locals, 1, &c);
    free(c.data);
}

void wasm_emit_rt_write_cstr(TextBuffer *code_sec) {
    TextBuffer c = {0};
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x45);
    wasm_byte(&c, 0x04); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x0F);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_STRLEN);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE);
    wasm_emit_func_body(code_sec, NULL, 0, &c);
    free(c.data);
}

void wasm_emit_rt_write_i64(TextBuffer *code_sec) {
    uint8_t locals[2] = {WASM_I32, WASM_I64};
    TextBuffer c = {0};
    wasm_byte(&c, 0x41); wasm_s32(&c, 60);
    wasm_byte(&c, 0x21); wasm_u32(&c, 2);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x42); wasm_s64(&c, 0);
    wasm_byte(&c, 0x53);
    wasm_byte(&c, 0x04); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x42); wasm_s64(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x7D);
    wasm_byte(&c, 0x21); wasm_u32(&c, 3);
    wasm_byte(&c, 0x05);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x21); wasm_u32(&c, 3);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x03); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x22); wasm_u32(&c, 2);
    wasm_byte(&c, 0x20); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 10);
    wasm_byte(&c, 0x82);
    wasm_byte(&c, 0xA7);
    wasm_byte(&c, 0x41); wasm_s32(&c, 48);
    wasm_byte(&c, 0x6A);
    wasm_byte(&c, 0x3A); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 10);
    wasm_byte(&c, 0x80);
    wasm_byte(&c, 0x22); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 0);
    wasm_byte(&c, 0x52);
    wasm_byte(&c, 0x0D); wasm_u32(&c, 0);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x42); wasm_s64(&c, 0);
    wasm_byte(&c, 0x53);
    wasm_byte(&c, 0x04); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x22); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 45);
    wasm_byte(&c, 0x3A); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 60);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE);
    wasm_emit_func_body(code_sec, locals, 2, &c);
    free(c.data);
}

void wasm_emit_rt_write_u64(TextBuffer *code_sec) {
    uint8_t locals[2] = {WASM_I32, WASM_I64};
    TextBuffer c = {0};
    wasm_byte(&c, 0x41); wasm_s32(&c, 60);
    wasm_byte(&c, 0x21); wasm_u32(&c, 2);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x21); wasm_u32(&c, 3);
    wasm_byte(&c, 0x03); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x22); wasm_u32(&c, 2);
    wasm_byte(&c, 0x20); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 10);
    wasm_byte(&c, 0x82);
    wasm_byte(&c, 0xA7);
    wasm_byte(&c, 0x41); wasm_s32(&c, 48);
    wasm_byte(&c, 0x6A);
    wasm_byte(&c, 0x3A); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 10);
    wasm_byte(&c, 0x80);
    wasm_byte(&c, 0x22); wasm_u32(&c, 3);
    wasm_byte(&c, 0x42); wasm_s64(&c, 0);
    wasm_byte(&c, 0x52);
    wasm_byte(&c, 0x0D); wasm_u32(&c, 0);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x41); wasm_s32(&c, 60);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE);
    wasm_emit_func_body(code_sec, locals, 2, &c);
    free(c.data);
}
