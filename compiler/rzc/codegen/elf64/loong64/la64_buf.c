#include "codegen/elf64/loong64/la64_internal.h"

#include <stdlib.h>

void la64_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }
void la64_b2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)v, (uint8_t)(v >> 8)};
    text_append_bytes(b, (const char *)d, 2);
}
void la64_b4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    text_append_bytes(b, (const char *)d, 4);
}
void la64_b8(TextBuffer *b, uint64_t v) {
    la64_b4(b, (uint32_t)v);
    la64_b4(b, (uint32_t)(v >> 32));
}
void la64_put4(char *dst, uint32_t v) {
    dst[0] = (char)v;
    dst[1] = (char)(v >> 8);
    dst[2] = (char)(v >> 16);
    dst[3] = (char)(v >> 24);
}
void la64_put8(char *dst, uint64_t v) {
    la64_put4(dst, (uint32_t)v);
    la64_put4(dst + 4, (uint32_t)(v >> 32));
}

int la64_new_label(LA64Ctx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void la64_bind_label(LA64Ctx *ctx, int id) { ctx->labels[id] = (int32_t)ctx->code.length; }

void la64_add_fixup(LA64Ctx *ctx, LA64Fixup f) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = f;
}

uint32_t la64_add_cstr(LA64Ctx *ctx, const char *s, size_t len) {
    uint32_t off = (uint32_t)ctx->rodata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rodata, s, len);
    }
    la64_b1(&ctx->rodata, 0);
    return off;
}

uint32_t la64_add_rodata8(LA64Ctx *ctx, const void *bytes) {
    while ((ctx->rodata.length & 7) != 0) {
        la64_b1(&ctx->rodata, 0);
    }
    uint32_t off = (uint32_t)ctx->rodata.length;
    text_append_bytes(&ctx->rodata, (const char *)bytes, 8);
    return off;
}

bool la64_is_slice(const Shape *s) { return s != NULL && s->kind == TYPE_ARRAY && s->count < 0; }

LA64Var *la64_find_var(LA64Ctx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) {
            return &ctx->vars[i];
        }
    }
    return NULL;
}

int la64_find_fn_label(const LA64Ctx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) {
            return ctx->funcs[i].label;
        }
    }
    return -1;
}

uint32_t la64_find_glob_off(const LA64Ctx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) {
            return ctx->globals[i].offset;
        }
    }
    return 0;
}

void la64_add_var(LA64Ctx *ctx, LA64Var v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}
