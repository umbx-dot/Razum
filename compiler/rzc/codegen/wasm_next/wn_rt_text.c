#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>

static void emit_text_copy(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I64};
    TextBuffer c = {0};
    wn_get(&c, 2); wn_call_rt(ctx, &c, WN_RT_STRLEN); wn_tee(&c, 3);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_byte(&c, 0x55);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_set(&c, 3);
    wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_i64_const(&c, 0); wn_byte(&c, 0x53);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_get(&c, 0); wn_get(&c, 2); wn_get(&c, 3); wn_call_rt(ctx, &c, WN_RT_MEMCPY);
    wn_get(&c, 0); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_i32_const(&c, 0); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3);
    wn_emit_func_body(cs, locs, 1, &c);
    free(c.data);
}

static void emit_text_concat(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[2] = {WN_I64, WN_I64};
    TextBuffer c = {0};
    wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN); wn_set(&c, 3);
    wn_get(&c, 2); wn_call_rt(ctx, &c, WN_RT_STRLEN); wn_tee(&c, 4);
    wn_get(&c, 3); wn_byte(&c, 0x7C); wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_byte(&c, 0x55);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_get(&c, 3); wn_byte(&c, 0x7D); wn_set(&c, 4);
    wn_byte(&c, 0x0B);
    wn_get(&c, 4); wn_i64_const(&c, 0); wn_byte(&c, 0x53);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_get(&c, 3); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_get(&c, 0); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_get(&c, 2); wn_get(&c, 4); wn_call_rt(ctx, &c, WN_RT_MEMCPY);
    wn_get(&c, 0); wn_get(&c, 3); wn_get(&c, 4); wn_byte(&c, 0x7C);
    if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_i32_const(&c, 0); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3); wn_get(&c, 4); wn_byte(&c, 0x7C);
    wn_emit_func_body(cs, locs, 2, &c);
    free(c.data);
}

static void emit_ulong_to_text(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[3] = {WN_I64, WN_I64, WN_I64};
    TextBuffer c = {0};
    wn_i64_const(&c, 160); wn_set(&c, 3);
    wn_get(&c, 2); wn_set(&c, 4);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_tee(&c, 3);
    if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_get(&c, 4); wn_i64_const(&c, 10); wn_byte(&c, 0x82); wn_byte(&c, 0xA7);
    wn_i32_const(&c, 48); wn_byte(&c, 0x6A);
    wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 4); wn_i64_const(&c, 10); wn_byte(&c, 0x80); wn_tee(&c, 4);
    wn_i64_const(&c, 0); wn_byte(&c, 0x52);
    wn_byte(&c, 0x0D); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_i64_const(&c, 160); wn_get(&c, 3); wn_byte(&c, 0x7D); wn_tee(&c, 5);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_byte(&c, 0x55);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_set(&c, 5);
    wn_byte(&c, 0x0B);
    wn_get(&c, 0);
    wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_get(&c, 5); wn_call_rt(ctx, &c, WN_RT_MEMCPY);
    wn_get(&c, 0); wn_get(&c, 5); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_i32_const(&c, 0); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 5);
    wn_emit_func_body(cs, locs, 3, &c);
    free(c.data);
}

static void emit_int_to_text(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_get(&c, 2); wn_i64_const(&c, 0); wn_byte(&c, 0x53);
    wn_byte(&c, 0x04); wn_byte(&c, WN_I64);
    wn_get(&c, 1); wn_i64_const(&c, 2); wn_byte(&c, 0x53);
    wn_byte(&c, 0x04); wn_byte(&c, WN_I64);
    wn_i64_const(&c, 0);
    wn_byte(&c, 0x05);
    wn_get(&c, 0); wn_i32_const(&c, 45); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 0); wn_ptr_const(ctx, &c, 1); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D);
    wn_i64_const(&c, 0); wn_get(&c, 2); wn_byte(&c, 0x7D);
    wn_call_rt(ctx, &c, WN_RT_ULONG_TO_TEXT);
    wn_i64_const(&c, 1); wn_byte(&c, 0x7C);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x05);
    wn_get(&c, 0); wn_get(&c, 1); wn_get(&c, 2);
    wn_call_rt(ctx, &c, WN_RT_ULONG_TO_TEXT);
    wn_byte(&c, 0x0B);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

static void emit_double_to_text(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[3] = {WN_I64, WN_I64, WN_I64};
    TextBuffer c = {0};
    wn_i64_const(&c, 0); wn_set(&c, 5);
    wn_get(&c, 2); wn_byte(&c, 0x44); wn_f64(&c, 0.0); wn_byte(&c, 0x63);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 0); wn_i32_const(&c, 45); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 0); wn_ptr_const(ctx, &c, 1); wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_set(&c, 0);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7D); wn_set(&c, 1);
    wn_get(&c, 2); wn_byte(&c, 0x9A); wn_set(&c, 2);
    wn_i64_const(&c, 1); wn_set(&c, 5);
    wn_byte(&c, 0x0B);
    wn_get(&c, 2); wn_byte(&c, 0xB0); wn_set(&c, 3);
    wn_get(&c, 0); wn_get(&c, 1); wn_get(&c, 3);
    wn_call_rt(ctx, &c, WN_RT_ULONG_TO_TEXT); wn_set(&c, 4);
    wn_get(&c, 0); wn_get(&c, 4); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_i32_const(&c, 0); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 5); wn_get(&c, 4); wn_byte(&c, 0x7C);
    wn_emit_func_body(cs, locs, 3, &c);
    free(c.data);
}

static void emit_parse_int(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[4] = {WN_I64, WN_I64, WN_I32, WN_I32};
    TextBuffer c = {0};
    wn_get(&c, 0); wn_ptr_op(ctx, &c, 0x45, 0x50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_i64_const(&c, 0); wn_set(&c, 1);
    wn_i64_const(&c, 0); wn_set(&c, 2);
    wn_i32_const(&c, 0); wn_set(&c, 3);
    wn_get(&c, 0); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_i32_const(&c, 45); wn_byte(&c, 0x46);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i32_const(&c, 1); wn_set(&c, 3);
    wn_i64_const(&c, 1); wn_set(&c, 1);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 0); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_i32_const(&c, 48); wn_byte(&c, 0x6B); wn_tee(&c, 4);
    wn_i32_const(&c, 10); wn_byte(&c, 0x4F); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 2); wn_i64_const(&c, 10); wn_byte(&c, 0x7E); wn_get(&c, 4); wn_byte(&c, 0xAD); wn_byte(&c, 0x7C); wn_set(&c, 2);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 1);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_byte(&c, 0x04); wn_byte(&c, WN_I64);
    wn_i64_const(&c, 0); wn_get(&c, 2); wn_byte(&c, 0x7D);
    wn_byte(&c, 0x05); wn_get(&c, 2); wn_byte(&c, 0x0B);
    wn_emit_func_body(cs, locs, 4, &c);
    free(c.data);
}

static void emit_parse_double(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_PARSE_INT); wn_byte(&c, 0xB9);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

void wn_rt_text(const WnCtx *ctx, TextBuffer *cs) {
    emit_text_copy(ctx, cs);
    emit_text_concat(ctx, cs);
    emit_int_to_text(ctx, cs);
    emit_ulong_to_text(ctx, cs);
    emit_double_to_text(ctx, cs);
    emit_parse_int(ctx, cs);
    emit_parse_double(ctx, cs);
}
