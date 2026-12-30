#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>

static void emit_write(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    if (ctx->is_wasip2) {
        uint8_t locs[1] = {WN_I32};
        wn_get(&c, 0); wn_i32_const(&c, 2); wn_byte(&c, 0x46);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
        wn_call_imp(&c, WN_P2_GET_STDERR);
        wn_byte(&c, 0x05);
        wn_call_imp(&c, WN_P2_GET_STDOUT);
        wn_byte(&c, 0x0B);
        wn_tee(&c, 3);
        wn_get(&c, 1);
        wn_get(&c, 2); wn_byte(&c, 0xA7);
        wn_i32_const(&c, 64);
        wn_call_imp(&c, WN_P2_OUT_WRITE);
        wn_get(&c, 3);
        wn_call_imp(&c, WN_P2_OUT_DROP);
        wn_emit_func_body(cs, locs, 1, &c);
    } else {
        wn_ptr_const(ctx, &c, 0); wn_get(&c, 1); wn_emit_store_ptr(ctx, &c, 0);
        wn_ptr_const(ctx, &c, 8); wn_get(&c, 2); wn_byte(&c, 0x37); wn_memarg(ctx, &c, 3, 0);
        wn_get(&c, 0);
        wn_ptr_const(ctx, &c, 0);
        wn_ptr_const(ctx, &c, 1);
        wn_ptr_const(ctx, &c, 16);
        wn_call_imp(&c, WN_P1_FD_WRITE);
        wn_byte(&c, 0x1A);
        wn_emit_func_body(cs, NULL, 0, &c);
    }
    free(c.data);
}

static void emit_write_cstr(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_get(&c, 1); wn_ptr_op(ctx, &c, 0x45, 0x50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_get(&c, 0); wn_get(&c, 1); wn_get(&c, 1);
    wn_call_rt(ctx, &c, WN_RT_STRLEN);
    wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

static void emit_write_u64(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[2] = {WN_I32, WN_I64};
    TextBuffer c = {0};
    wn_i32_const(&c, 128); wn_set(&c, 2);
    wn_get(&c, 1); wn_set(&c, 3);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_i32_const(&c, 1); wn_byte(&c, 0x6B); wn_tee(&c, 2);
    if (ctx->is_wasm64) { wn_byte(&c, 0xAD); }
    wn_get(&c, 3); wn_i64_const(&c, 10); wn_byte(&c, 0x82); wn_byte(&c, 0xA7);
    wn_i32_const(&c, 48); wn_byte(&c, 0x6A);
    wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3); wn_i64_const(&c, 10); wn_byte(&c, 0x80); wn_tee(&c, 3);
    wn_i64_const(&c, 0); wn_byte(&c, 0x52);
    wn_byte(&c, 0x0D); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_get(&c, 0);
    wn_get(&c, 2); if (ctx->is_wasm64) { wn_byte(&c, 0xAD); }
    wn_i32_const(&c, 128); wn_get(&c, 2); wn_byte(&c, 0x6B); wn_byte(&c, 0xAD);
    wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_emit_func_body(cs, locs, 2, &c);
    free(c.data);
}

static void emit_write_i64(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_get(&c, 1); wn_i64_const(&c, 0); wn_byte(&c, 0x53);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_ptr_const(ctx, &c, 96); wn_i32_const(&c, 45); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 0); wn_ptr_const(ctx, &c, 96); wn_i64_const(&c, 1); wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_get(&c, 0); wn_i64_const(&c, 0); wn_get(&c, 1); wn_byte(&c, 0x7D);
    wn_call_rt(ctx, &c, WN_RT_WRITE_U64);
    wn_byte(&c, 0x05);
    wn_get(&c, 0); wn_get(&c, 1); wn_call_rt(ctx, &c, WN_RT_WRITE_U64);
    wn_byte(&c, 0x0B);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

static void emit_write_f64(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[3] = {WN_I64, WN_I64, WN_I32};
    TextBuffer c = {0};
    wn_get(&c, 1); wn_byte(&c, 0x44); wn_f64(&c, 0.0); wn_byte(&c, 0x63);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_ptr_const(ctx, &c, 96); wn_i32_const(&c, 45); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 0); wn_ptr_const(ctx, &c, 96); wn_i64_const(&c, 1); wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_get(&c, 1); wn_byte(&c, 0x9A); wn_set(&c, 1);
    wn_byte(&c, 0x0B);
    wn_get(&c, 1); wn_byte(&c, 0xB0); wn_set(&c, 2);
    wn_get(&c, 0); wn_get(&c, 2); wn_call_rt(ctx, &c, WN_RT_WRITE_I64);
    wn_get(&c, 1); wn_get(&c, 2); wn_byte(&c, 0xB9); wn_byte(&c, 0xA1);
    wn_byte(&c, 0x44); wn_f64(&c, 1000000.0); wn_byte(&c, 0xA2);
    wn_byte(&c, 0x44); wn_f64(&c, 0.5); wn_byte(&c, 0xA0);
    wn_byte(&c, 0xB0); wn_set(&c, 3);
    wn_ptr_const(ctx, &c, 96); wn_i32_const(&c, 46); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_i32_const(&c, 102); wn_set(&c, 4);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 4); if (ctx->is_wasm64) { wn_byte(&c, 0xAD); }
    wn_get(&c, 3); wn_i64_const(&c, 10); wn_byte(&c, 0x82); wn_byte(&c, 0xA7);
    wn_i32_const(&c, 48); wn_byte(&c, 0x6A);
    wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3); wn_i64_const(&c, 10); wn_byte(&c, 0x80); wn_set(&c, 3);
    wn_get(&c, 4); wn_i32_const(&c, 1); wn_byte(&c, 0x6B); wn_tee(&c, 4);
    wn_i32_const(&c, 96); wn_byte(&c, 0x4A);
    wn_byte(&c, 0x0D); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_get(&c, 0); wn_ptr_const(ctx, &c, 96); wn_i64_const(&c, 7); wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_emit_func_body(cs, locs, 3, &c);
    free(c.data);
}

static void emit_read_byte(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    if (ctx->is_wasip2) {
        uint8_t locs[1] = {WN_I32};
        wn_call_imp(&c, WN_P2_GET_STDIN); wn_tee(&c, 1);
        wn_i64_const(&c, 1); wn_i32_const(&c, 64);
        wn_call_imp(&c, WN_P2_IN_READ);
        wn_get(&c, 1); wn_call_imp(&c, WN_P2_IN_DROP);
        wn_i32_const(&c, 64); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
        wn_byte(&c, 0x45);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
        wn_i32_const(&c, 64); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 8);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
        wn_i32_const(&c, 64); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 4);
        wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
        wn_byte(&c, 0x05); wn_i32_const(&c, -1); wn_byte(&c, 0x0B);
        wn_byte(&c, 0x05); wn_i32_const(&c, -2); wn_byte(&c, 0x0B);
        wn_emit_func_body(cs, locs, 1, &c);
    } else {
        wn_ptr_const(ctx, &c, 0); wn_ptr_const(ctx, &c, 32); wn_emit_store_ptr(ctx, &c, 0);
        wn_ptr_const(ctx, &c, 8); wn_i64_const(&c, 1); wn_byte(&c, 0x37); wn_memarg(ctx, &c, 3, 0);
        wn_get(&c, 0); wn_ptr_const(ctx, &c, 0); wn_ptr_const(ctx, &c, 1); wn_ptr_const(ctx, &c, 16);
        wn_call_imp(&c, WN_P1_FD_READ);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
        wn_i32_const(&c, -2);
        wn_byte(&c, 0x05);
        wn_ptr_const(ctx, &c, 16); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0);
        wn_i64_const(&c, 0); wn_byte(&c, 0x51);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
        wn_i32_const(&c, -1);
        wn_byte(&c, 0x05);
        wn_ptr_const(ctx, &c, 32); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
        wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
        wn_emit_func_body(cs, NULL, 0, &c);
    }
    free(c.data);
}

static void emit_clock_ns(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    if (ctx->is_wasip2) {
        wn_get(&c, 0); wn_i32_const(&c, 1); wn_byte(&c, 0x46);
        wn_byte(&c, 0x04); wn_byte(&c, WN_I64); wn_call_imp(&c, WN_P2_MONO_NOW);
        wn_byte(&c, 0x05); wn_i32_const(&c, 64); wn_call_imp(&c, WN_P2_WALL_NOW);
        wn_i32_const(&c, 64); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0);
        wn_i64_const(&c, 1000000000LL); wn_byte(&c, 0x7E);
        wn_i32_const(&c, 64); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 8);
        wn_byte(&c, 0xAD); wn_byte(&c, 0x7C); wn_byte(&c, 0x0B);
    } else {
        wn_get(&c, 0); wn_i64_const(&c, 1); wn_ptr_const(ctx, &c, 48);
        wn_call_imp(&c, WN_P1_CLOCK_TIME_GET); wn_byte(&c, 0x1A);
        wn_ptr_const(ctx, &c, 48); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0);
    }
    wn_emit_func_body(cs, NULL, 0, &c); free(c.data);
}

void wn_rt_io(const WnCtx *ctx, TextBuffer *cs) {
    emit_write(ctx, cs); emit_write_cstr(ctx, cs); emit_write_i64(ctx, cs);
    emit_write_u64(ctx, cs); emit_write_f64(ctx, cs); emit_read_byte(ctx, cs);
    TextBuffer ri = {0};
    uint8_t rl[2] = {WN_I64, WN_I32};
    wn_i64_const(&ri, 0); wn_set(&ri, 2);
    wn_byte(&ri, 0x02); wn_byte(&ri, WN_VOID);
    wn_byte(&ri, 0x03); wn_byte(&ri, WN_VOID);
    wn_i32_const(&ri, 0); wn_call_rt(ctx, &ri, WN_RT_READ_BYTE); wn_tee(&ri, 3);
    wn_i32_const(&ri, 0); wn_byte(&ri, 0x48); wn_byte(&ri, 0x0D); wn_u32(&ri, 1);
    wn_get(&ri, 3); wn_i32_const(&ri, 10); wn_byte(&ri, 0x46); wn_byte(&ri, 0x0D); wn_u32(&ri, 1);
    wn_get(&ri, 2); wn_i64_const(&ri, 1); wn_byte(&ri, 0x7C); wn_get(&ri, 1); wn_byte(&ri, 0x53);
    wn_byte(&ri, 0x04); wn_byte(&ri, WN_VOID);
    wn_get(&ri, 0); wn_get(&ri, 2); if (!ctx->is_wasm64) { wn_byte(&ri, 0xA7); } wn_ptr_op(ctx, &ri, 0x6A, 0x7C);
    wn_get(&ri, 3); wn_byte(&ri, 0x3A); wn_memarg(ctx, &ri, 0, 0);
    wn_get(&ri, 2); wn_i64_const(&ri, 1); wn_byte(&ri, 0x7C); wn_set(&ri, 2);
    wn_byte(&ri, 0x0B);
    wn_byte(&ri, 0x0C); wn_u32(&ri, 0);
    wn_byte(&ri, 0x0B); wn_byte(&ri, 0x0B);
    wn_get(&ri, 0); wn_get(&ri, 2); if (!ctx->is_wasm64) { wn_byte(&ri, 0xA7); } wn_ptr_op(ctx, &ri, 0x6A, 0x7C);
    wn_i32_const(&ri, 0); wn_byte(&ri, 0x3A); wn_memarg(ctx, &ri, 0, 0);
    wn_get(&ri, 2); wn_byte(&ri, 0xA7);
    wn_emit_func_body(cs, rl, 2, &ri); free(ri.data);
    TextBuffer r0 = {0}; wn_i32_const(&r0, 0); wn_emit_func_body(cs, NULL, 0, &r0); free(r0.data);
    TextBuffer rd = {0}; wn_byte(&rd, 0x44); wn_f64(&rd, 0.0); wn_emit_func_body(cs, NULL, 0, &rd); free(rd.data);
    emit_clock_ns(ctx, cs);
}
