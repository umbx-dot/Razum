#include "codegen/wasm/wasm.h"

#include <stdlib.h>

void wasm_emit_rt_write_f64(TextBuffer *code_sec) {
    uint8_t locals[3] = {WASM_I64, WASM_I64, WASM_I32};
    TextBuffer c = {0};
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x44); wasm_f64(&c, 0.0);
    wasm_byte(&c, 0x63);
    wasm_byte(&c, 0x04); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x41); wasm_s32(&c, 16);
    wasm_byte(&c, 0x41); wasm_s32(&c, 45);
    wasm_byte(&c, 0x3A); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 16);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x9A);
    wasm_byte(&c, 0x21); wasm_u32(&c, 1);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0xB0);
    wasm_byte(&c, 0x21); wasm_u32(&c, 2);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE_I64);
    wasm_byte(&c, 0x20); wasm_u32(&c, 1);
    wasm_byte(&c, 0x20); wasm_u32(&c, 2);
    wasm_byte(&c, 0xB9);
    wasm_byte(&c, 0xA1);
    wasm_byte(&c, 0x44); wasm_f64(&c, 1000000.0);
    wasm_byte(&c, 0xA2);
    wasm_byte(&c, 0x44); wasm_f64(&c, 0.5);
    wasm_byte(&c, 0xA0);
    wasm_byte(&c, 0xB0);
    wasm_byte(&c, 0x21); wasm_u32(&c, 3);
    wasm_byte(&c, 0x41); wasm_s32(&c, 16);
    wasm_byte(&c, 0x41); wasm_s32(&c, 46);
    wasm_byte(&c, 0x3A); wasm_u32(&c, 0); wasm_u32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 22);
    wasm_byte(&c, 0x21); wasm_u32(&c, 4);
    wasm_byte(&c, 0x03); wasm_byte(&c, WASM_VOID);
    wasm_byte(&c, 0x20); wasm_u32(&c, 4);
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
    wasm_byte(&c, 0x21); wasm_u32(&c, 3);
    wasm_byte(&c, 0x20); wasm_u32(&c, 4);
    wasm_byte(&c, 0x41); wasm_s32(&c, 1);
    wasm_byte(&c, 0x6B);
    wasm_byte(&c, 0x22); wasm_u32(&c, 4);
    wasm_byte(&c, 0x41); wasm_s32(&c, 16);
    wasm_byte(&c, 0x4A);
    wasm_byte(&c, 0x0D); wasm_u32(&c, 0);
    wasm_byte(&c, 0x0B);
    wasm_byte(&c, 0x20); wasm_u32(&c, 0);
    wasm_byte(&c, 0x41); wasm_s32(&c, 16);
    wasm_byte(&c, 0x41); wasm_s32(&c, 7);
    wasm_byte(&c, 0x10); wasm_u32(&c, WASM_FN_WRITE);
    wasm_emit_func_body(code_sec, locals, 3, &c);
    free(c.data);
}

void wasm_emit_runtime_bodies(TextBuffer *code_sec) {
    wasm_emit_rt_write(code_sec);
    wasm_emit_rt_strlen(code_sec);
    wasm_emit_rt_write_cstr(code_sec);
    wasm_emit_rt_write_i64(code_sec);
    wasm_emit_rt_write_u64(code_sec);
    wasm_emit_rt_write_f64(code_sec);
    wasm_emit_rt_alloc(code_sec);
    wasm_emit_rt_clock_ns(code_sec);
    wasm_emit_rt_getenv(code_sec);
    wasm_emit_rt_write_file(code_sec);
    wasm_emit_rt_read_file(code_sec);
    wasm_emit_rt_stat_kind(code_sec);
}
