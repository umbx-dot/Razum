#include "codegen/elf64/s390x/s390_internal.h"

#include <stdlib.h>
#include <string.h>

void s390_b1(TextBuffer *b, uint8_t v) { text_append_bytes(b, (const char *)&v, 1); }

void s390_be2(TextBuffer *b, uint16_t v) {
    uint8_t d[2] = {(uint8_t)(v >> 8), (uint8_t)v};
    text_append_bytes(b, (const char *)d, 2);
}

void s390_be4(TextBuffer *b, uint32_t v) {
    uint8_t d[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    text_append_bytes(b, (const char *)d, 4);
}

void s390_be8(TextBuffer *b, uint64_t v) {
    s390_be4(b, (uint32_t)(v >> 32));
    s390_be4(b, (uint32_t)v);
}

void s390_put_be2(char *dst, uint16_t v) {
    dst[0] = (char)(v >> 8);
    dst[1] = (char)v;
}

void s390_put_be4(char *dst, uint32_t v) {
    dst[0] = (char)(v >> 24);
    dst[1] = (char)(v >> 16);
    dst[2] = (char)(v >> 8);
    dst[3] = (char)v;
}

void s390_put_be8(char *dst, uint64_t v) {
    s390_put_be4(dst, (uint32_t)(v >> 32));
    s390_put_be4(dst + 4, (uint32_t)v);
}

int s390_new_label(S390Ctx *ctx) {
    if (ctx->label_count == ctx->label_cap) {
        ctx->label_cap = ctx->label_cap == 0 ? 64 : ctx->label_cap * 2;
        ctx->labels = realloc(ctx->labels, (size_t)ctx->label_cap * sizeof *ctx->labels);
    }
    int id = ctx->label_count++;
    ctx->labels[id] = -1;
    return id;
}

void s390_bind_label(S390Ctx *ctx, int id) { ctx->labels[id] = (int32_t)ctx->code.length; }

void s390_add_fixup(S390Ctx *ctx, S390Fixup f) {
    if (ctx->fix_count == ctx->fix_cap) {
        ctx->fix_cap = ctx->fix_cap == 0 ? 64 : ctx->fix_cap * 2;
        ctx->fixups = realloc(ctx->fixups, (size_t)ctx->fix_cap * sizeof *ctx->fixups);
    }
    ctx->fixups[ctx->fix_count++] = f;
}

uint32_t s390_add_cstr(S390Ctx *ctx, const char *s, size_t len) {
    if ((ctx->rodata.length & 1) != 0) {
        s390_b1(&ctx->rodata, 0);
    }
    uint32_t off = (uint32_t)ctx->rodata.length;
    if (len > 0) {
        text_append_bytes(&ctx->rodata, s, len);
    }
    s390_b1(&ctx->rodata, 0);
    return off;
}

uint32_t s390_add_rodata8_be(S390Ctx *ctx, double v) {
    while ((ctx->rodata.length & 7) != 0) {
        s390_b1(&ctx->rodata, 0);
    }
    uint32_t off = (uint32_t)ctx->rodata.length;
    uint64_t bits = 0;
    memcpy(&bits, &v, 8);
    s390_be8(&ctx->rodata, bits);
    return off;
}

bool s390_is_slice(const Shape *s) {
    return s != NULL && s->kind == TYPE_ARRAY && s->count < 0;
}

bool s390_is_ref_param(const Symbol *sym) {
    return sym != NULL && sym->kind == SYMBOL_PARAMETER && sym->is_reference && !s390_is_slice(sym->shape);
}

bool s390_is_narrow_int(ValueType t) {
    return t == TYPE_BOOL || t == TYPE_CHAR || t == TYPE_BYTE || t == TYPE_SBYTE ||
           t == TYPE_SHORT || t == TYPE_USHORT || t == TYPE_INT || t == TYPE_UINT;
}

bool s390_is_unsigned(ValueType t) {
    return t == TYPE_BOOL || t == TYPE_CHAR || t == TYPE_BYTE || t == TYPE_USHORT ||
           t == TYPE_UINT || t == TYPE_ULONG || t == TYPE_POINTER || t == TYPE_STRING;
}

S390Var *s390_find_var(S390Ctx *ctx, const Symbol *sym) {
    for (int i = 0; i < ctx->var_count; i++) {
        if (ctx->vars[i].symbol == sym) { return &ctx->vars[i]; }
    }
    return NULL;
}

int s390_find_fn_label(const S390Ctx *ctx, const Function *fn) {
    for (int i = 0; i < ctx->func_count; i++) {
        if (ctx->funcs[i].function == fn) { return ctx->funcs[i].label; }
    }
    return -1;
}

uint32_t s390_find_glob_off(const S390Ctx *ctx, const GlobalVariable *g) {
    for (int i = 0; i < ctx->global_count; i++) {
        if (ctx->globals[i].global == g) { return ctx->globals[i].offset; }
    }
    return 0;
}

void s390_add_var(S390Ctx *ctx, S390Var v) {
    if (ctx->var_count == ctx->var_cap) {
        ctx->var_cap = ctx->var_cap == 0 ? 32 : ctx->var_cap * 2;
        ctx->vars = realloc(ctx->vars, (size_t)ctx->var_cap * sizeof *ctx->vars);
    }
    ctx->vars[ctx->var_count++] = v;
}
