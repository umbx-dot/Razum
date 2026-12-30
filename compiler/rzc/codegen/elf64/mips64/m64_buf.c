#include "codegen/elf64/mips64/m64_internal.h"

#include <stdlib.h>

void m64_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void m64_b2(TextBuffer *b, bool le, uint16_t v) {
    uint8_t d[2] = {
        le ? (uint8_t)v : (uint8_t)(v >> 8),
        le ? (uint8_t)(v >> 8) : (uint8_t)v,
    };
    text_append_bytes(b, (const char *)d, 2);
}

void m64_b4(TextBuffer *b, bool le, uint32_t v) {
    uint8_t d[4];
    m64_put4((char *)d, le, v);
    text_append_bytes(b, (const char *)d, 4);
}

void m64_b8(TextBuffer *b, bool le, uint64_t v) {
    uint8_t d[8];
    m64_put8((char *)d, le, v);
    text_append_bytes(b, (const char *)d, 8);
}

void m64_put4(char *dst, bool le, uint32_t v) {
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

void m64_put8(char *dst, bool le, uint64_t v) {
    if (le) {
        m64_put4(dst, true, (uint32_t)v);
        m64_put4(dst + 4, true, (uint32_t)(v >> 32));
    } else {
        m64_put4(dst, false, (uint32_t)(v >> 32));
        m64_put4(dst + 4, false, (uint32_t)v);
    }
}

int m64_new_label(M64Ctx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void m64_bind_label(M64Ctx *ctx, int id) { ctx->labels[id] = (int32_t)ctx->code.length; }

void m64_add_fixup(M64Ctx *ctx, M64Fixup f) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = f;
}

void m64_add_dfixup(M64Ctx *ctx, M64DataFixup f) {
    if (ctx->dfix_count == ctx->dfix_cap) {
        ctx->dfix_cap = ctx->dfix_cap == 0 ? 32 : ctx->dfix_cap * 2;
        ctx->dfixups = realloc(ctx->dfixups, (size_t)ctx->dfix_cap * sizeof *ctx->dfixups);
    }
    ctx->dfixups[ctx->dfix_count++] = f;
}

uint32_t m64_add_cstr(M64Ctx *ctx, const char *s, size_t len) {
    uint32_t off = (uint32_t)ctx->rodata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rodata, s, len);
    }
    m64_b1(&ctx->rodata, 0);
    return off;
}

uint32_t m64_add_rodata8(M64Ctx *ctx, const void *bytes) {
    while ((ctx->rodata.length & 7) != 0) {
        m64_b1(&ctx->rodata, 0);
    }
    uint32_t off = (uint32_t)ctx->rodata.length;
    text_append_bytes(&ctx->rodata, (const char *)bytes, 8);
    return off;
}

bool m64_is_slice(const Shape *s) { return s != NULL && s->kind == TYPE_ARRAY && s->count < 0; }
bool m64_is_sret(const Shape *s) { return s != NULL && s->kind == TYPE_STRUCT; }
int32_t m64_align16(int32_t n) { return (n + 15) & ~15; }

M64Var *m64_find_var(M64Ctx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) { return &ctx->vars[i]; }
    }
    return NULL;
}

int m64_find_fn_label(const M64Ctx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) { return ctx->funcs[i].label; }
    }
    return -1;
}

uint32_t m64_find_glob_off(const M64Ctx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) { return ctx->globals[i].offset; }
    }
    return 0;
}

void m64_add_var(M64Ctx *ctx, M64Var v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}

int32_t m64_alloc_sret_tmp(M64Ctx *ctx, int32_t size) {
    int32_t sz = m64_align16(size < 16 ? 16 : size);
    ctx->sret_cursor += sz;
    return ctx->sret_cursor;
}

void m64_free_ctx(M64Ctx *ctx) {
    free(ctx->code.data);
    free(ctx->rodata.data);
    free(ctx->data.data);
    free(ctx->fixups);
    free(ctx->dfixups);
    free(ctx->labels);
    free(ctx->vars);
}
