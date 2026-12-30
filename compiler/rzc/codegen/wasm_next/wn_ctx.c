#include "codegen/wasm_next/wn_internal.h"

#include <stdlib.h>
#include <string.h>

uint32_t wn_add_data(WnCtx *ctx, const void *bytes, size_t len, uint32_t align) {
    if (align > 1) {
        while ((ctx->data.length & (align - 1)) != 0) {
            wn_byte(&ctx->data, 0);
        }
    }
    uint32_t addr = WN_DATA_BASE + (uint32_t)ctx->data.length;
    if (bytes != NULL && len > 0) {
        text_append_bytes(&ctx->data, (const char *)bytes, len);
    } else {
        for (size_t i = 0; i < len; i++) {
            wn_byte(&ctx->data, 0);
        }
    }
    return addr;
}

uint32_t wn_add_cstr(WnCtx *ctx, const char *bytes, size_t len) {
    uint32_t addr = WN_DATA_BASE + (uint32_t)ctx->data.length;
    if (len > 0) {
        text_append_bytes(&ctx->data, bytes, len);
    }
    wn_byte(&ctx->data, 0);
    return addr;
}

uint32_t wn_alloc_local(WnCtx *ctx, uint8_t wt) {
    if (ctx->local_count == ctx->local_cap) {
        ctx->local_cap = ctx->local_cap == 0 ? 32 : ctx->local_cap * 2;
        ctx->local_types = realloc(ctx->local_types, (size_t)ctx->local_cap);
    }
    uint32_t idx = (uint32_t)(ctx->param_slot_count + ctx->local_count);
    ctx->local_types[ctx->local_count++] = wt;
    return idx;
}

void wn_add_var(WnCtx *ctx, WnVar v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}

WnVar *wn_find_var(WnCtx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int wn_find_func_index(const WnCtx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return (int)ctx->funcs[i].func_index;
        }
    }
    return -1;
}

uint32_t wn_find_table_index(const WnCtx *ctx, const Function *fn) {
    if (fn == NULL) {
        return 0;
    }
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return ctx->funcs[i].table_index;
        }
    }
    return 0;
}

uint32_t wn_find_global_addr(const WnCtx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].address;
        }
    }
    return WN_DATA_BASE;
}

int32_t wn_alloc_sret_tmp(WnCtx *ctx, int32_t size) {
    int32_t sz = (size < 8 ? 8 : size);
    sz = (sz + 15) & ~15;
    if (ctx->sret_cursor + sz > ctx->sret_end) {
        return ctx->sret_base;
    }
    int32_t off = ctx->sret_cursor;
    ctx->sret_cursor += sz;
    return off;
}

uint32_t wn_intern_sig(WnCtx *ctx, const WnSig *sig) {
    for (int i = 0; i < ctx->extra_sig_count; i++) {
        const WnSig *e = &ctx->extra_sigs[i];
        if (e->param_count == sig->param_count && e->ret_count == sig->ret_count &&
            memcmp(e->params, sig->params, sig->param_count) == 0 &&
            memcmp(e->rets, sig->rets, sig->ret_count) == 0) {
            return ctx->extra_type_base + (uint32_t)i;
        }
    }
    if (ctx->extra_sig_count == ctx->extra_sig_cap) {
        ctx->extra_sig_cap = ctx->extra_sig_cap == 0 ? 16 : ctx->extra_sig_cap * 2;
        ctx->extra_sigs = realloc(ctx->extra_sigs, (size_t)ctx->extra_sig_cap * sizeof *ctx->extra_sigs);
    }
    uint32_t idx = ctx->extra_type_base + (uint32_t)ctx->extra_sig_count;
    ctx->extra_sigs[ctx->extra_sig_count++] = *sig;
    return idx;
}

void wn_emit_func_body(TextBuffer *code_sec, const uint8_t *locals, int count, const TextBuffer *instrs) {
    TextBuffer body = {0};
    int groups = 0;
    for (int i = 0; i < count;) {
        int j = i + 1;
        while (j < count && locals[j] == locals[i]) { j++; }
        groups++;
        i = j;
    }
    wn_u32(&body, (uint32_t)groups);
    for (int i = 0; i < count;) {
        int j = i + 1;
        while (j < count && locals[j] == locals[i]) { j++; }
        wn_u32(&body, (uint32_t)(j - i));
        wn_byte(&body, locals[i]);
        i = j;
    }
    if (instrs->length > 0) {
        text_append_bytes(&body, instrs->data, instrs->length);
    }
    wn_byte(&body, 0x0B);
    wn_u32(code_sec, (uint32_t)body.length);
    text_append_bytes(code_sec, body.data, body.length);
    free(body.data);
}
