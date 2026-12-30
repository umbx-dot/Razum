#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>

static void emit_alloc(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t P = wn_ptr_t(ctx), locs[2] = {P, P};
    TextBuffer c = {0};
    wn_byte(&c, 0x23); wn_u32(&c, WN_GLOBAL_HEAP); wn_set(&c, 1);
    wn_get(&c, 1); wn_get(&c, 0);
    wn_ptr_const(ctx, &c, 7); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_ptr_const(ctx, &c, -8); wn_ptr_op(ctx, &c, 0x71, 0x83);
    wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_tee(&c, 2);
    wn_byte(&c, 0x3F); wn_byte(&c, 0x00);
    wn_ptr_const(ctx, &c, 16); wn_ptr_op(ctx, &c, 0x74, 0x86);
    wn_ptr_op(ctx, &c, 0x4B, 0x56);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_byte(&c, 0x3F); wn_byte(&c, 0x00);
    wn_ptr_const(ctx, &c, 16); wn_ptr_op(ctx, &c, 0x74, 0x86);
    wn_ptr_op(ctx, &c, 0x6B, 0x7D);
    wn_ptr_const(ctx, &c, 65535); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_ptr_const(ctx, &c, 16); wn_ptr_op(ctx, &c, 0x76, 0x88);
    wn_byte(&c, 0x40); wn_byte(&c, 0x00); wn_byte(&c, 0x1A); wn_byte(&c, 0x0B);
    wn_get(&c, 2); wn_byte(&c, 0x24); wn_u32(&c, WN_GLOBAL_HEAP); wn_get(&c, 1);
    wn_emit_func_body(cs, locs, 2, &c); free(c.data);
}

static void emit_strlen(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I64};
    TextBuffer c = {0};
    wn_get(&c, 0); wn_ptr_op(ctx, &c, 0x45, 0x50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_i64_const(&c, 0); wn_set(&c, 1);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID); wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 0); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x45); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 1);
    wn_byte(&c, 0x0C); wn_u32(&c, 0); wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_get(&c, 1); wn_emit_func_body(cs, locs, 1, &c); free(c.data);
}

static void emit_memcpy(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I64};
    TextBuffer c = {0};
    wn_i64_const(&c, 0); wn_set(&c, 3);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_get(&c, 2); wn_byte(&c, 0x5A);
    wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 0); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_get(&c, 1); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 3);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0B);
    wn_emit_func_body(cs, locs, 1, &c);
    free(c.data);
}

static void emit_memset(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I64};
    TextBuffer c = {0};
    wn_i64_const(&c, 0); wn_set(&c, 3);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_get(&c, 2); wn_byte(&c, 0x5A);
    wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 0); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_get(&c, 1);
    wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 3); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 3);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0B);
    wn_emit_func_body(cs, locs, 1, &c);
    free(c.data);
}

static void emit_strcmp(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[3] = {WN_I64, WN_I32, WN_I32};
    TextBuffer c = {0};
    wn_i64_const(&c, 0); wn_set(&c, 2);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 0); wn_get(&c, 2); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_tee(&c, 3);
    wn_get(&c, 1); wn_get(&c, 2); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_tee(&c, 4);
    wn_byte(&c, 0x47);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_get(&c, 4); wn_byte(&c, 0x6B); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_byte(&c, 0x45);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i32_const(&c, 0); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);
    wn_get(&c, 2); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 2);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_i32_const(&c, 0);
    wn_emit_func_body(cs, locs, 3, &c);
    free(c.data);
}

static void emit_find_char(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[2] = {WN_I64, WN_I32};
    TextBuffer c = {0};
    wn_get(&c, 0); wn_ptr_op(ctx, &c, 0x45, 0x50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i64_const(&c, -1); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);
    wn_i64_const(&c, 0); wn_set(&c, 2);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 0); wn_get(&c, 2); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_tee(&c, 3);
    wn_get(&c, 1); wn_i32_const(&c, 255); wn_byte(&c, 0x71); wn_byte(&c, 0x46);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_byte(&c, 0x45); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 2); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 2);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0B);
    wn_i64_const(&c, -1);
    wn_emit_func_body(cs, locs, 2, &c);
    free(c.data);
}

static void emit_find_byte(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I64};
    TextBuffer c = {0};
    wn_i64_const(&c, 0); wn_set(&c, 3);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_get(&c, 1); wn_byte(&c, 0x59);
    wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 0); wn_get(&c, 3); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 2); wn_i32_const(&c, 255); wn_byte(&c, 0x71); wn_byte(&c, 0x46);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 3); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_i64_const(&c, 1); wn_byte(&c, 0x7C); wn_set(&c, 3);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0B);
    wn_i64_const(&c, -1);
    wn_emit_func_body(cs, locs, 1, &c);
    free(c.data);
}

static void emit_json_ascii_end(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[1] = {WN_I32};
    TextBuffer c = {0};
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_get(&c, 1); wn_byte(&c, 0x4E);
    wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 0); wn_get(&c, 2); if (ctx->is_wasm64) { wn_byte(&c, 0xAC); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0); wn_tee(&c, 3);
    wn_i32_const(&c, 32); wn_byte(&c, 0x48);
    wn_get(&c, 3); wn_i32_const(&c, 34); wn_byte(&c, 0x46); wn_byte(&c, 0x72);
    wn_get(&c, 3); wn_i32_const(&c, 92); wn_byte(&c, 0x46); wn_byte(&c, 0x72);
    wn_get(&c, 3); wn_i32_const(&c, 127); wn_byte(&c, 0x4F); wn_byte(&c, 0x72);
    wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 2); wn_i32_const(&c, 1); wn_byte(&c, 0x6A); wn_set(&c, 2);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0B);
    wn_get(&c, 2);
    wn_emit_func_body(cs, locs, 1, &c);
    free(c.data);
}

void wn_rt_core(const WnCtx *ctx, TextBuffer *cs) {
    emit_alloc(ctx, cs);
    emit_strlen(ctx, cs);
    emit_memcpy(ctx, cs);
    emit_memset(ctx, cs);
    emit_strcmp(ctx, cs);
    emit_find_char(ctx, cs);
    emit_find_byte(ctx, cs);
    emit_json_ascii_end(ctx, cs);
}
