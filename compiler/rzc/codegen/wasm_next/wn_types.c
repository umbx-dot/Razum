#include "codegen/wasm_next/wn_internal.h"

static void imp_entry(TextBuffer *s, const char *mod, const char *name, uint32_t tidx) {
    wn_str(s, mod);
    wn_str(s, name);
    wn_byte(s, 0x00);
    wn_u32(s, tidx);
}

static void emit_p1_types(TextBuffer *ts) {
    uint8_t I = WN_I32, L = WN_I64;
    uint8_t p_fdw[] = {I, L, L, L}, p_exit[] = {I}, p_2l[] = {L, L};
    uint8_t p_clk[] = {I, L, L}, p_open[] = {I, I, L, L, I, L, L, I, L};
    uint8_t p_1i[] = {I}, p_p1[] = {I, L, L}, p_ren[] = {I, L, L, I, L, L};
    uint8_t p_st[] = {I, I, L, L}, ri[] = {I};
    wn_sig(ts, 4, p_fdw, 1, ri); wn_sig(ts, 1, p_exit, 0, NULL); wn_sig(ts, 2, p_2l, 1, ri);
    wn_sig(ts, 2, p_2l, 1, ri); wn_sig(ts, 3, p_clk, 1, ri); wn_sig(ts, 4, p_fdw, 1, ri);
    wn_sig(ts, 2, p_2l, 1, ri); wn_sig(ts, 2, p_2l, 1, ri); wn_sig(ts, 9, p_open, 1, ri);
    wn_sig(ts, 1, p_1i, 1, ri); wn_sig(ts, 3, p_p1, 1, ri); wn_sig(ts, 3, p_p1, 1, ri);
    wn_sig(ts, 3, p_p1, 1, ri); wn_sig(ts, 6, p_ren, 1, ri); wn_sig(ts, 4, p_st, 1, ri);
}

static void emit_p2_types(TextBuffer *ts) {
    uint8_t I = WN_I32, L = WN_I64;
    uint8_t ri[] = {I}, rl[] = {L};
    uint8_t p1i[] = {I}, p1l[] = {L}, p2i[] = {I, I};
    uint8_t p4i[] = {I, I, I, I}, p_il_i[] = {I, L, I};
    uint8_t p_l_i[] = {L, I}, p7i[] = {I, I, I, I, I, I, I};
    uint8_t p_i2li[] = {I, L, L, I}, p_3il_i[] = {I, I, I, L, I};
    uint8_t p15i[15];
    for (int i = 0; i < 15; i++) { p15i[i] = I; }
    wn_sig(ts, 0, NULL, 1, ri); wn_sig(ts, 0, NULL, 1, ri); wn_sig(ts, 0, NULL, 1, ri);
    wn_sig(ts, 1, p1i, 0, NULL); wn_sig(ts, 1, p1i, 0, NULL); wn_sig(ts, 1, p1i, 0, NULL);
    wn_sig(ts, 4, p4i, 0, NULL); wn_sig(ts, 3, p_il_i, 0, NULL);
    wn_sig(ts, 1, p1i, 0, NULL); wn_sig(ts, 1, p1i, 0, NULL);
    wn_sig(ts, 1, p1i, 0, NULL); wn_sig(ts, 0, NULL, 1, rl);
    wn_sig(ts, 1, p1l, 1, ri); wn_sig(ts, 2, p_l_i, 0, NULL);
    wn_sig(ts, 1, p1i, 0, NULL); wn_sig(ts, 7, p7i, 0, NULL);
    wn_sig(ts, 2, p2i, 0, NULL); wn_sig(ts, 4, p_i2li, 0, NULL);
    wn_sig(ts, 5, p_3il_i, 0, NULL); wn_sig(ts, 4, p4i, 0, NULL);
    wn_sig(ts, 4, p4i, 0, NULL); wn_sig(ts, 4, p4i, 0, NULL);
    wn_sig(ts, 7, p7i, 0, NULL); wn_sig(ts, 0, NULL, 1, ri);
    wn_sig(ts, 2, p2i, 0, NULL); wn_sig(ts, 15, p15i, 0, NULL);
    wn_sig(ts, 2, p2i, 0, NULL); wn_sig(ts, 2, p2i, 0, NULL);
    wn_sig(ts, 2, p2i, 0, NULL); wn_sig(ts, 2, p2i, 0, NULL);
    wn_sig(ts, 15, p15i, 0, NULL); wn_sig(ts, 2, p2i, 0, NULL);
    wn_sig(ts, 2, p2i, 0, NULL); wn_sig(ts, 4, p4i, 0, NULL);
    wn_sig(ts, 1, p1i, 0, NULL);
}

void wn_emit_import_types(const WnCtx *ctx, TextBuffer *ts) {
    if (ctx->is_wasip2) {
        emit_p2_types(ts);
    } else {
        emit_p1_types(ts);
    }
}

void wn_emit_rt_types(const WnCtx *ctx, TextBuffer *ts) {
    uint8_t P = wn_ptr_t(ctx), I = WN_I32, L = WN_I64, D = WN_F64;
    uint8_t rp[] = {P}, ri[] = {I}, rl[] = {L}, rd[] = {D};
    uint8_t p1p[] = {P}, p1i[] = {I}, p1l[] = {L};
    uint8_t p_ppl[] = {P, P, L}, p_pil[] = {P, I, L}, p_pp[] = {P, P};
    uint8_t p_pi[] = {P, I}, p_pli[] = {P, L, I}, p_pii[] = {P, I, I};
    uint8_t p_ipl[] = {I, P, L}, p_ip[] = {I, P}, p_il[] = {I, L}, p_id[] = {I, D};
    uint8_t p_pl[] = {P, L}, p_plp[] = {P, L, P}, p_pll[] = {P, L, L}, p_pld[] = {P, L, D};
    uint8_t p_ppi[] = {P, P, I}, p7l[] = {L, L, L, L, L, L, L};
    wn_sig(ts, 1, p1p, 1, rp);
    wn_sig(ts, 1, p1p, 1, rl);
    wn_sig(ts, 3, p_ppl, 0, NULL);
    wn_sig(ts, 3, p_pil, 0, NULL);
    wn_sig(ts, 2, p_pp, 1, ri);
    wn_sig(ts, 2, p_pi, 1, rl);
    wn_sig(ts, 3, p_pli, 1, rl);
    wn_sig(ts, 3, p_pii, 1, ri);
    wn_sig(ts, 3, p_ipl, 0, NULL);
    wn_sig(ts, 2, p_ip, 0, NULL);
    wn_sig(ts, 2, p_il, 0, NULL);
    wn_sig(ts, 2, p_il, 0, NULL);
    wn_sig(ts, 2, p_id, 0, NULL);
    wn_sig(ts, 1, p1i, 1, ri);
    wn_sig(ts, 2, p_pl, 1, ri);
    wn_sig(ts, 0, NULL, 1, ri);
    wn_sig(ts, 0, NULL, 1, rd);
    wn_sig(ts, 1, p1i, 1, rl);
    wn_sig(ts, 3, p_plp, 1, rl);
    wn_sig(ts, 3, p_plp, 1, rl);
    wn_sig(ts, 3, p_pll, 1, rl);
    wn_sig(ts, 3, p_pll, 1, rl);
    wn_sig(ts, 3, p_pld, 1, rl);
    wn_sig(ts, 1, p1p, 1, rl);
    wn_sig(ts, 1, p1p, 1, rd);
    wn_sig(ts, 1, p1p, 1, rp);
    wn_sig(ts, 3, p_ppi, 1, ri);
    wn_sig(ts, 1, p1p, 1, rp);
    wn_sig(ts, 1, p1p, 1, ri);
    wn_sig(ts, 7, p7l, 1, rl);
    (void)p1l;
}

void wn_emit_imports(const WnCtx *ctx, TextBuffer *is) {
    if (!ctx->is_wasip2) {
        static const char *const m = "wasi_snapshot_preview1";
        static const char *const n[WN_P1_COUNT] = {
            "fd_write", "proc_exit", "args_sizes_get", "args_get", "clock_time_get",
            "fd_read", "environ_sizes_get", "environ_get", "path_open", "fd_close",
            "path_create_directory", "path_unlink_file", "path_remove_directory",
            "path_rename", "path_filestat_get",
        };
        wn_u32(is, WN_P1_COUNT);
        for (uint32_t i = 0; i < WN_P1_COUNT; i++) {
            imp_entry(is, m, n[i], i);
        }
        return;
    }
    static const char *const mods[WN_P2_COUNT] = {
        "wasi:cli/stdout@0.2.0", "wasi:cli/stderr@0.2.0", "wasi:cli/stdin@0.2.0",
        "wasi:cli/exit@0.2.0", "wasi:cli/environment@0.2.0", "wasi:cli/environment@0.2.0",
        "wasi:io/streams@0.2.0", "wasi:io/streams@0.2.0", "wasi:io/streams@0.2.0",
        "wasi:io/streams@0.2.0", "wasi:clocks/wall-clock@0.2.0",
        "wasi:clocks/monotonic-clock@0.2.0", "wasi:clocks/monotonic-clock@0.2.0",
        "wasi:random/random@0.2.0", "wasi:filesystem/preopens@0.2.0",
        "wasi:filesystem/types@0.2.0", "wasi:filesystem/types@0.2.0",
        "wasi:filesystem/types@0.2.0", "wasi:filesystem/types@0.2.0",
        "wasi:filesystem/types@0.2.0", "wasi:filesystem/types@0.2.0",
        "wasi:filesystem/types@0.2.0", "wasi:filesystem/types@0.2.0",
        "wasi:sockets/instance-network@0.2.0", "wasi:sockets/tcp-create-socket@0.2.0",
        "wasi:sockets/tcp@0.2.0", "wasi:sockets/tcp@0.2.0", "wasi:sockets/tcp@0.2.0",
        "wasi:sockets/tcp@0.2.0", "wasi:sockets/tcp@0.2.0", "wasi:sockets/tcp@0.2.0",
        "wasi:sockets/tcp@0.2.0", "wasi:sockets/udp-create-socket@0.2.0",
        "wasi:sockets/ip-name-lookup@0.2.0", "wasi:io/poll@0.2.0",
    };
    static const char *const names[WN_P2_COUNT] = {
        "get-stdout", "get-stderr", "get-stdin", "exit", "get-environment", "get-arguments",
        "[method]output-stream.blocking-write-and-flush", "[method]input-stream.blocking-read",
        "[resource-drop]output-stream", "[resource-drop]input-stream", "now", "now",
        "subscribe-duration", "get-random-bytes", "get-directories",
        "[method]descriptor.open-at", "[method]descriptor.stat", "[method]descriptor.read",
        "[method]descriptor.write", "[method]descriptor.create-directory-at",
        "[method]descriptor.unlink-file-at", "[method]descriptor.remove-directory-at",
        "[method]descriptor.rename-at", "instance-network", "create-tcp-socket",
        "[method]tcp-socket.start-bind", "[method]tcp-socket.finish-bind",
        "[method]tcp-socket.start-listen", "[method]tcp-socket.finish-listen",
        "[method]tcp-socket.accept", "[method]tcp-socket.start-connect",
        "[method]tcp-socket.finish-connect", "create-udp-socket", "resolve-addresses",
        "[method]pollable.block",
    };
    wn_u32(is, WN_P2_COUNT);
    for (uint32_t i = 0; i < WN_P2_COUNT; i++) {
        imp_entry(is, mods[i], names[i], i);
    }
}

void wn_emit_user_types(WnCtx *ctx, bool has_main, TextBuffer *ts) {
    uint8_t P = wn_ptr_t(ctx);
    for (int i = 0; i < ctx->func_count; i++) {
        const Function *fn = ctx->funcs[i].function;
        bool sret = wn_is_sret(fn->return_shape);
        uint8_t params[128];
        uint32_t np = 0;
        if (sret) { params[np++] = P; }
        for (int p = 0; p < fn->parameters.count && np < 126; p++) {
            const Parameter *pm = LIST_AT(fn->parameters, Parameter, p);
            if (wn_is_slice(pm->shape)) { params[np++] = P; params[np++] = WN_I64; }
            else { params[np++] = wn_val_t(ctx, pm->type); }
        }
        uint8_t rets[2];
        uint32_t nr = 0;
        if (!sret && fn->return_type != TYPE_VOID) {
            if (wn_is_slice(fn->return_shape)) { rets[nr++] = P; rets[nr++] = WN_I64; }
            else { rets[nr++] = wn_val_t(ctx, fn->return_type); }
        }
        wn_sig(ts, np, params, nr, rets);
    }
    if (has_main) { wn_sig(ts, 0, NULL, 0, NULL); }
    if (ctx->is_wasip2) {
        uint8_t cr[] = {WN_I32, WN_I32, WN_I32, WN_I32}, r[] = {WN_I32};
        wn_sig(ts, 4, cr, 1, r);
    }
    for (int i = 0; i < ctx->extra_sig_count; i++) {
        const WnSig *sg = &ctx->extra_sigs[i];
        wn_sig(ts, sg->param_count, sg->params, sg->ret_count, sg->rets);
    }
}
