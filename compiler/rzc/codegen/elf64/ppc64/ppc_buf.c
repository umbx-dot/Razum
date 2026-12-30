#include "codegen/elf64/ppc64/ppc_internal.h"

#include <stdlib.h>

void ppc_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void ppc_b2(TextBuffer *b, bool le, uint16_t v) {
    uint8_t d[2];
    if (le) {
        d[0] = (uint8_t)v;
        d[1] = (uint8_t)(v >> 8);
    } else {
        d[0] = (uint8_t)(v >> 8);
        d[1] = (uint8_t)v;
    }
    text_append_bytes(b, (const char *)d, 2);
}

void ppc_b4(TextBuffer *b, bool le, uint32_t v) {
    uint8_t d[4];
    if (le) {
        d[0] = (uint8_t)v;
        d[1] = (uint8_t)(v >> 8);
        d[2] = (uint8_t)(v >> 16);
        d[3] = (uint8_t)(v >> 24);
    } else {
        d[0] = (uint8_t)(v >> 24);
        d[1] = (uint8_t)(v >> 16);
        d[2] = (uint8_t)(v >> 8);
        d[3] = (uint8_t)v;
    }
    text_append_bytes(b, (const char *)d, 4);
}

void ppc_b8(TextBuffer *b, bool le, uint64_t v) {
    if (le) {
        ppc_b4(b, true, (uint32_t)v);
        ppc_b4(b, true, (uint32_t)(v >> 32));
    } else {
        ppc_b4(b, false, (uint32_t)(v >> 32));
        ppc_b4(b, false, (uint32_t)v);
    }
}

void ppc_put4(char *dst, bool le, uint32_t v) {
    if (le) {
        dst[0] = (char)v;
        dst[1] = (char)(v >> 8);
        dst[2] = (char)(v >> 16);
        dst[3] = (char)(v >> 24);
    } else {
        dst[0] = (char)(v >> 24);
        dst[1] = (char)(v >> 16);
        dst[2] = (char)(v >> 8);
        dst[3] = (char)v;
    }
}

void ppc_put8(char *dst, bool le, uint64_t v) {
    if (le) {
        ppc_put4(dst, true, (uint32_t)v);
        ppc_put4(dst + 4, true, (uint32_t)(v >> 32));
    } else {
        ppc_put4(dst, false, (uint32_t)(v >> 32));
        ppc_put4(dst + 4, false, (uint32_t)v);
    }
}

void ppc_emit(PPCCtx *ctx, uint32_t insn) { ppc_b4(&ctx->code, ctx->little_endian, insn); }

int ppc_new_label(PPCCtx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void ppc_bind_label(PPCCtx *ctx, int id) { ctx->labels[id] = (int32_t)ctx->code.length; }

void ppc_add_fixup(PPCCtx *ctx, PPCFixup f) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = f;
}

void ppc_add_dfixup(PPCCtx *ctx, PPCDataFixup f) {
    if (ctx->dfix_count == ctx->dfix_cap) {
        ctx->dfix_cap = ctx->dfix_cap == 0 ? 32 : ctx->dfix_cap * 2;
        ctx->dfixups = realloc(ctx->dfixups, (size_t)ctx->dfix_cap * sizeof *ctx->dfixups);
    }
    ctx->dfixups[ctx->dfix_count++] = f;
}

uint32_t ppc_add_cstr(PPCCtx *ctx, const char *s, size_t len) {
    uint32_t off = (uint32_t)ctx->rodata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rodata, s, len);
    }
    ppc_b1(&ctx->rodata, 0);
    return off;
}

uint32_t ppc_add_rodata8(PPCCtx *ctx, const void *bytes) {
    while ((ctx->rodata.length & 7) != 0) {
        ppc_b1(&ctx->rodata, 0);
    }
    uint32_t off = (uint32_t)ctx->rodata.length;
    uint64_t val = 0;
    const uint8_t *p = (const uint8_t *)bytes;
    for (int i = 0; i < 8; i++) {
        val |= ((uint64_t)p[i]) << (i * 8);
    }
    ppc_b8(&ctx->rodata, ctx->little_endian, val);
    return off;
}

bool ppc_is_slice(const Shape *s) { return s != NULL && s->kind == TYPE_ARRAY && s->count < 0; }

bool ppc_is_sret(const Shape *s) { return s != NULL && s->kind == TYPE_STRUCT; }

int32_t ppc_align16(int32_t n) { return (n + 15) & ~15; }

PPCVar *ppc_find_var(PPCCtx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int ppc_find_fn_label(const PPCCtx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return ctx->funcs[i].label;
        }
    }
    return -1;
}

uint32_t ppc_find_glob_off(const PPCCtx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].offset;
        }
    }
    return 0;
}

void ppc_add_var(PPCCtx *ctx, PPCVar v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}

int32_t ppc_alloc_sret_tmp(PPCCtx *ctx, int32_t size) {
    int32_t sz = ppc_align16(size < 16 ? 16 : size);
    ctx->sret_cursor += sz;
    return ctx->sret_cursor;
}

void ppc_free_ctx(PPCCtx *ctx) {
    free(ctx->code.data);
    free(ctx->rodata.data);
    free(ctx->data.data);
    free(ctx->fixups);
    free(ctx->dfixups);
    free(ctx->labels);
    free(ctx->vars);
}
