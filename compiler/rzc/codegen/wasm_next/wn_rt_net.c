#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>

static void emit_sock_addr_args(TextBuffer *c, uint32_t addr_ptr_l) {
    wn_i32_const(c, 0);
    wn_get(c, addr_ptr_l); wn_byte(c, 0x2F); wn_u32(c, 1); wn_u32(c, 2);
    wn_get(c, addr_ptr_l); wn_byte(c, 0x2D); wn_u32(c, 0); wn_u32(c, 4);
    wn_get(c, addr_ptr_l); wn_byte(c, 0x2D); wn_u32(c, 0); wn_u32(c, 5);
    wn_get(c, addr_ptr_l); wn_byte(c, 0x2D); wn_u32(c, 0); wn_u32(c, 6);
    wn_get(c, addr_ptr_l); wn_byte(c, 0x2D); wn_u32(c, 0); wn_u32(c, 7);
    for (int i = 0; i < 6; i++) {
        wn_i32_const(c, 0);
    }
}

static void emit_match_two(TextBuffer *c, int64_t a, int64_t b) {
    wn_get(c, 0); wn_i64_const(c, a); wn_byte(c, 0x51);
    wn_get(c, 0); wn_i64_const(c, b); wn_byte(c, 0x51);
    wn_byte(c, 0x72);
}

static void emit_syscall_p2(const WnCtx *ctx, TextBuffer *cs) {
    uint8_t locs[3] = {WN_I32, WN_I32, WN_I64};
    TextBuffer c = {0};
    emit_match_two(&c, 198, 41);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_byte(&c, 0xA7); wn_i32_const(&c, 0xFF); wn_byte(&c, 0x71);
    wn_i32_const(&c, 2); wn_byte(&c, 0x46);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i32_const(&c, 0); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_UDP_NEW);
    wn_byte(&c, 0x05);
    wn_i32_const(&c, 0); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_NEW);
    wn_byte(&c, 0x0B);
    wn_i32_const(&c, 512); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i64_const(&c, -1); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_i32_const(&c, 512); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 4); wn_byte(&c, 0xAD); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);

    emit_match_two(&c, 200, 49);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_call_imp(&c, WN_P2_NET_INST); wn_set(&c, 7);
    wn_get(&c, 2); wn_byte(&c, 0xA7); wn_set(&c, 8);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_get(&c, 7);
    emit_sock_addr_args(&c, 8);
    wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_START_BIND);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_FINISH_BIND);
    wn_i32_const(&c, 512); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x04); wn_byte(&c, WN_I64); wn_i64_const(&c, -1); wn_byte(&c, 0x05); wn_i64_const(&c, 0); wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 201, 50);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_START_LISTEN);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_FINISH_LISTEN);
    wn_i32_const(&c, 512); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x04); wn_byte(&c, WN_I64); wn_i64_const(&c, -1); wn_byte(&c, 0x05); wn_i64_const(&c, 0); wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 242, 288);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_ACCEPT);
    wn_i32_const(&c, 512); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID); wn_i64_const(&c, -1); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_i32_const(&c, 512); wn_byte(&c, 0x28); wn_memarg(ctx, &c, 2, 4); wn_byte(&c, 0xAD); wn_byte(&c, 0x0F);
    wn_byte(&c, 0x0B);

    emit_match_two(&c, 203, 42);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_call_imp(&c, WN_P2_NET_INST); wn_set(&c, 7);
    wn_get(&c, 2); wn_byte(&c, 0xA7); wn_set(&c, 8);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_get(&c, 7);
    emit_sock_addr_args(&c, 8);
    wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_START_CONN);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_TCP_FINISH_CONN);
    wn_i32_const(&c, 512); wn_byte(&c, 0x2D); wn_memarg(ctx, &c, 0, 0);
    wn_byte(&c, 0x04); wn_byte(&c, WN_I64); wn_i64_const(&c, -1); wn_byte(&c, 0x05); wn_i64_const(&c, 0); wn_byte(&c, 0x0B);
    wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 64, 1);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_get(&c, 2); wn_byte(&c, 0xA7); wn_get(&c, 3);
    wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_get(&c, 3); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 57, 3);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 94, 231);
    emit_match_two(&c, 93, 60); wn_byte(&c, 0x72);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_call_imp(&c, WN_P2_EXIT);
    wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 172, 39);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i64_const(&c, 1); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 278, 318);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 2); wn_i32_const(&c, 512); wn_call_imp(&c, WN_P2_RANDOM_BYTES);
    wn_get(&c, 2); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    emit_match_two(&c, 113, 228);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_call_rt(ctx, &c, WN_RT_CLOCK_NS); wn_set(&c, 9);
    wn_get(&c, 2); wn_byte(&c, 0xA7); wn_get(&c, 9); wn_i64_const(&c, 1000000000LL); wn_byte(&c, 0x80);
    wn_byte(&c, 0x37); wn_memarg(ctx, &c, 3, 0);
    wn_get(&c, 2); wn_byte(&c, 0xA7); wn_get(&c, 9); wn_i64_const(&c, 1000000000LL); wn_byte(&c, 0x82);
    wn_byte(&c, 0x37); wn_memarg(ctx, &c, 3, 8);
    wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);

    wn_i64_const(&c, 0);
    wn_emit_func_body(cs, locs, 3, &c);
    free(c.data);
}

static void emit_syscall_p1(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    emit_match_two(&c, 64, 1);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_get(&c, 2); wn_get(&c, 3);
    wn_call_rt(ctx, &c, WN_RT_WRITE);
    wn_get(&c, 3); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    emit_match_two(&c, 94, 231);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_get(&c, 1); wn_byte(&c, 0xA7); wn_call_imp(&c, WN_P1_PROC_EXIT);
    wn_i64_const(&c, 0); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    emit_match_two(&c, 172, 39);
    wn_byte(&c, 0x04); wn_byte(&c, WN_VOID);
    wn_i64_const(&c, 1); wn_byte(&c, 0x0F); wn_byte(&c, 0x0B);
    wn_i64_const(&c, -38);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

void wn_rt_net(const WnCtx *ctx, TextBuffer *cs) {
    if (ctx->is_wasip2) {
        emit_syscall_p2(ctx, cs);
    } else {
        emit_syscall_p1(ctx, cs);
    }
}

void wn_rt_start_body(const WnCtx *ctx, const Function *main_fn, uint32_t main_idx, TextBuffer *cs) {
    TextBuffer s = {0};
    uint8_t locs[1] = {WN_I32};
    for (int p = 0; p < main_fn->parameters.count; p++) {
        const Parameter *pm = LIST_AT(main_fn->parameters, Parameter, p);
        if (wn_is_slice(pm->shape)) {
            wn_ptr_const(ctx, &s, 0);
            wn_i64_const(&s, 0);
        } else {
            wn_zero_const(&s, wn_val_t(ctx, pm->type));
        }
    }
    wn_byte(&s, 0x10); wn_u32(&s, main_idx);
    if (main_fn->return_type != TYPE_VOID) {
        wn_emit_cast(ctx, &s, main_fn->return_type, TYPE_INT);
        wn_tee(&s, 0);
        wn_byte(&s, 0x04); wn_byte(&s, WN_VOID);
        wn_get(&s, 0);
        wn_call_imp(&s, ctx->is_wasip2 ? WN_P2_EXIT : WN_P1_PROC_EXIT);
        wn_byte(&s, 0x0B);
    }
    wn_emit_func_body(cs, main_fn->return_type != TYPE_VOID ? locs : NULL,
                      main_fn->return_type != TYPE_VOID ? 1 : 0, &s);
    free(s.data);
}

void wn_rt_cabi_realloc(const WnCtx *ctx, TextBuffer *cs) {
    TextBuffer c = {0};
    wn_get(&c, 3);
    wn_call_rt(ctx, &c, WN_RT_ALLOC);
    wn_emit_func_body(cs, NULL, 0, &c);
    free(c.data);
}

void wn_emit_rt_bodies(const WnCtx *ctx, TextBuffer *cs) {
    wn_rt_core(ctx, cs);
    wn_rt_io(ctx, cs);
    wn_rt_text(ctx, cs);
    wn_rt_fs(ctx, cs);
    wn_rt_net(ctx, cs);
}
