#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>

static void emit_getenv_p1(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t P = wn_ptr_t(ctx);
    uint8_t locs[8] = {WN_I64, P, P, P, P, P, P, P};
    TextBuffer c = {0};
    wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN); wn_set(&c, 1);
    wn_ptr_const(ctx, &c, 256); wn_ptr_const(ctx, &c, 272);
    wn_call_imp(&c, WN_P1_ENVIRON_SIZES_GET);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_ptr_const(ctx, &c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 256); wn_emit_load_ptr(ctx, &c, 0); wn_set(&c, 2);
    wn_ptr_const(ctx, &c, 272); wn_emit_load_ptr(ctx, &c, 0); wn_set(&c, 3);
    wn_get(&c, 2); wn_ptr_op(ctx, &c, 0x45, 0x50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_ptr_const(ctx, &c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_get(&c, 2); wn_ptr_const(ctx, &c, ctx->is_wasm64 ? 8 : 4); wn_ptr_op(ctx, &c, 0x6C, 0x7E);
    wn_call_rt(ctx, &c, WN_RT_ALLOC); wn_set(&c, 4);
    wn_get(&c, 3); wn_call_rt(ctx, &c, WN_RT_ALLOC); wn_set(&c, 5);
    wn_get(&c, 4); wn_get(&c, 5); wn_call_imp(&c, WN_P1_ENVIRON_GET); wn_byte(&c, 0x1A);
    wn_ptr_const(ctx, &c, 0); wn_set(&c, 6);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 6); wn_get(&c, 2); wn_ptr_op(ctx, &c, 0x4E, 0x5A); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 4); wn_get(&c, 6);
    wn_ptr_const(ctx, &c, ctx->is_wasm64 ? 8 : 4); wn_ptr_op(ctx, &c, 0x6C, 0x7E);
    wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_emit_load_ptr(ctx, &c, 0); wn_set(&c, 7);
    wn_ptr_const(ctx, &c, 0); wn_set(&c, 8);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 8); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_ptr_op(ctx, &c, 0x4E, 0x5A); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 7); wn_get(&c, 8); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 0); wn_get(&c, 8); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x47); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 8); wn_ptr_const(ctx, &c, 1); wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_set(&c, 8);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_get(&c, 8); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_ptr_op(ctx, &c, 0x46, 0x51);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 7); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_i32_const(&c, '='); wn_byte(&c, 0x46);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 7); wn_get(&c, 1); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_ptr_const(ctx, &c, 1); wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_byte(&c, 0x0F); wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_get(&c, 6); wn_ptr_const(ctx, &c, 1); wn_ptr_op(ctx, &c, 0x6A, 0x7C); wn_set(&c, 6);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 0);
    wn_emit_func_body(cs, locs, 8, &c);
    free(c.data);
}

static void emit_write_file_p1(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[2] = {WN_I32, WN_I64};
    TextBuffer c = {0};
    wn_i32_const(&c, 3); wn_i32_const(&c, 0);
    wn_get(&c, 0); wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN);
    wn_get(&c, 2); wn_byte(&c, 0x04); wn_byte(&c, WN_I32);
    wn_i32_const(&c, 1); wn_byte(&c, 0x05); wn_i32_const(&c, 9); wn_byte(&c, 0x0B);
    wn_i64_const(&c, 0x200042); wn_i64_const(&c, 0x200042);
    wn_get(&c, 2); wn_ptr_const(ctx, &c, 288);
    wn_call_imp(&c, WN_P1_PATH_OPEN);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i32_const(&c, -1); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 288); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 0); wn_set(&c, 3);
    wn_get(&c, 1); wn_call_rt(ctx, &c, WN_RT_STRLEN); wn_set(&c, 4);
    wn_get(&c, 3); wn_get(&c, 1); wn_get(&c, 4); wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_get(&c, 3); wn_call_imp(&c, WN_P1_FD_CLOSE); wn_byte(&c, 0x1A);
    wn_i32_const(&c, 0);
    wn_emit_func_body(cs, locs, 2, &c);
    free(c.data);
}

static void emit_read_file_p1(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t P = wn_ptr_t(ctx);
    uint8_t locs[4] = {WN_I64, WN_I32, P, WN_I64};
    TextBuffer c = {0};
    wn_i32_const(&c, 3); wn_i32_const(&c, 0);
    wn_get(&c, 0); wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN);
    wn_ptr_const(ctx, &c, 320); wn_call_imp(&c, WN_P1_PATH_FILESTAT);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_ptr_const(ctx, &c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 352); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0); wn_set(&c, 1);
    wn_i32_const(&c, 3); wn_i32_const(&c, 0);
    wn_get(&c, 0); wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN);
    wn_i32_const(&c, 0); wn_i64_const(&c, 0x200002); wn_i64_const(&c, 0x200002);
    wn_i32_const(&c, 0); wn_ptr_const(ctx, &c, 288);
    wn_call_imp(&c, WN_P1_PATH_OPEN);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_ptr_const(ctx, &c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 288); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 0); wn_set(&c, 2);
    wn_get(&c, 1); wn_i64_const(&c, 1); wn_byte(&c, 0x7C);
    if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); }
    wn_call_rt(ctx, &c, WN_RT_ALLOC); wn_set(&c, 3);
    wn_i64_const(&c, 0); wn_set(&c, 4);
    wn_byte(&c, 0x02); wn_byte(&c, WN_VOID);
    wn_byte(&c, 0x03); wn_byte(&c, WN_VOID);
    wn_get(&c, 4); wn_get(&c, 1); wn_byte(&c, 0x5A); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_ptr_const(ctx, &c, 296);
    wn_get(&c, 3); wn_get(&c, 4); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_emit_store_ptr(ctx, &c, 0);
    wn_ptr_const(ctx, &c, 304);
    wn_get(&c, 1); wn_get(&c, 4); wn_byte(&c, 0x7D);
    wn_byte(&c, 0x37); wn_memarg(ctx, &c, 3, 0);
    wn_get(&c, 2); wn_ptr_const(ctx, &c, 296); wn_ptr_const(ctx, &c, 1); wn_ptr_const(ctx, &c, 312);
    wn_call_imp(&c, WN_P1_FD_READ); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_ptr_const(ctx, &c, 312); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0);
    wn_i64_const(&c, 0); wn_byte(&c, 0x51); wn_byte(&c, 0x0D); wn_u32(&c, 1);
    wn_get(&c, 4); wn_ptr_const(ctx, &c, 312); wn_byte(&c, 0x29); wn_memarg(ctx, &c, 3, 0);
    wn_byte(&c, 0x7C); wn_set(&c, 4);
    wn_byte(&c, 0x0C); wn_u32(&c, 0);
    wn_byte(&c, 0x0B); wn_byte(&c, 0x0B);
    wn_get(&c, 3); wn_get(&c, 4); if (!ctx->is_wasm64) { wn_byte(&c, 0xA7); } wn_ptr_op(ctx, &c, 0x6A, 0x7C);
    wn_i32_const(&c, 0); wn_byte(&c, 0x3A); wn_memarg(ctx, &c, 0, 0);
    wn_get(&c, 2); wn_call_imp(&c, WN_P1_FD_CLOSE); wn_byte(&c, 0x1A);
    wn_get(&c, 3);
    wn_emit_func_body(cs, locs, 4, &c);
    free(c.data);
}

static void emit_stat_kind_p1(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_i32_const(&c, 3); wn_i32_const(&c, 0);
    wn_get(&c, 0); wn_get(&c, 0); wn_call_rt(ctx, &c, WN_RT_STRLEN);
    wn_ptr_const(ctx, &c, 320); wn_call_imp(&c, WN_P1_PATH_FILESTAT);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i32_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_ptr_const(ctx, &c, 336); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

static void emit_fs_p2(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c0 = {0};
    wn_i32_const(&c0, 256); wn_call_imp(&c0, WN_P2_GET_ENV);
    wn_i32_const(&c0, 0);
    wn_emit_func_body(cs, NULL, 0, &c0); free(c0.data);

    TextBuffer cw = {0};
    uint8_t wl[1] = {WN_I32};
    wn_i32_const(&cw, 256); wn_call_imp(&cw, WN_P2_GET_DIRS);
    wn_i32_const(&cw, 256); wn_byte(&cw, 0x28); wn_memarg(ctx, &cw, 2, 0); wn_tee(&cw, 3);
    wn_byte(&cw, 0x45); wn_byte(&cw, 0x04); wn_byte(&cw, WN_VOID); wn_i32_const(&cw, -1); wn_byte(&cw, 0x0F); wn_byte(&cw, 0x0B);
    wn_get(&cw, 3); wn_byte(&cw, 0x28); wn_memarg(ctx, &cw, 2, 0);
    wn_i32_const(&cw, 0); wn_get(&cw, 0); wn_get(&cw, 0); wn_call_rt(ctx, &cw, WN_RT_STRLEN); wn_byte(&cw, 0xA7);
    wn_i32_const(&cw, 1); wn_i32_const(&cw, 2); wn_i32_const(&cw, 288);
    wn_call_imp(&cw, WN_P2_FS_OPEN);
    wn_i32_const(&cw, 288); wn_byte(&cw, 0x28); wn_memarg(ctx, &cw, 2, 4);
    wn_get(&cw, 1); wn_get(&cw, 1); wn_call_rt(ctx, &cw, WN_RT_STRLEN); wn_byte(&cw, 0xA7);
    wn_i64_const(&cw, 0); wn_i32_const(&cw, 304);
    wn_call_imp(&cw, WN_P2_FS_WRITE);
    wn_i32_const(&cw, 0);
    wn_emit_func_body(cs, wl, 1, &cw); free(cw.data);

    TextBuffer cr = {0};
    wn_i32_const(&cr, 256); wn_call_imp(&cr, WN_P2_GET_DIRS);
    wn_i32_const(&cr, 0);
    wn_emit_func_body(cs, NULL, 0, &cr); free(cr.data);

    TextBuffer cst = {0};
    wn_i32_const(&cst, 256); wn_call_imp(&cst, WN_P2_GET_DIRS);
    wn_i32_const(&cst, 256); wn_byte(&cst, 0x28); wn_memarg(ctx, &cst, 2, 0);
    wn_byte(&cst, 0x45); wn_byte(&cst, 0x04); wn_byte(&cst, WN_I32); wn_i32_const(&cst, 0);
    wn_byte(&cst, 0x05);
    wn_i32_const(&cst, 256); wn_byte(&cst, 0x28); wn_memarg(ctx, &cst, 2, 0);
    wn_byte(&cst, 0x28); wn_memarg(ctx, &cst, 2, 0);
    wn_i32_const(&cst, 320); wn_call_imp(&cst, WN_P2_FS_STAT);
    wn_i32_const(&cst, 320); wn_byte(&cst, 0x2D); wn_memarg(ctx, &cst, 0, 0);
    wn_byte(&cst, 0x0B);
    wn_emit_func_body(cs, NULL, 0, &cst); free(cst.data);
}

void wn_rt_fs(const WnCtx *ctx, TextBuffer *cs) {
    if (ctx->is_wasip2) {
        emit_fs_p2(ctx, cs);
    } else {
        emit_getenv_p1(ctx, cs);
        emit_write_file_p1(ctx, cs);
        emit_read_file_p1(ctx, cs);
        emit_stat_kind_p1(ctx, cs);
    }
}
