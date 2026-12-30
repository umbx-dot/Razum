#include "codegen/elf64/sparc64/s64_internal.h"

#include <stdlib.h>

static void s64_patch_adr64(char *dst, uint8_t rd, uint64_t val) {
    uint32_t hi = (uint32_t)(val >> 32), lo = (uint32_t)val;
    s64_put4(dst + 0, ((uint32_t)rd << 25) | (4u << 22) | ((hi >> 10) & 0x3FFFFFu));
    s64_put4(dst + 4, (2u << 30) | ((uint32_t)rd << 25) | (0x02u << 19) | ((uint32_t)rd << 14) | (1u << 13) | (hi & 0x3FFu));
    s64_put4(dst + 8, (2u << 30) | ((uint32_t)rd << 25) | (0x25u << 19) | ((uint32_t)rd << 14) | (1u << 13) | (1u << 12) | 32u);
    s64_put4(dst + 12, ((uint32_t)S_G5 << 25) | (4u << 22) | ((lo >> 10) & 0x3FFFFFu));
    s64_put4(dst + 16, (2u << 30) | ((uint32_t)S_G5 << 25) | (0x02u << 19) | ((uint32_t)S_G5 << 14) | (1u << 13) | (lo & 0x3FFu));
    s64_put4(dst + 20, (2u << 30) | ((uint32_t)rd << 25) | (0x02u << 19) | ((uint32_t)rd << 14) | S_G5);
}

static void s64_patch_code(S64Ctx *ctx, uint64_t code_vaddr, uint64_t rodata_vaddr, uint64_t data_vaddr) {
    for (int i = 0; i < ctx->fix_count; i++) {
        S64Fixup f = ctx->fixups[i];
        if (f.kind == S64_FIX_CALL || f.kind == S64_FIX_BA) {
            int64_t disp = ((int64_t)ctx->labels[f.target] - (int64_t)f.code_offset) >> 2;
            if (f.kind == S64_FIX_CALL) {
                s64_put4(ctx->code.data + f.code_offset, (1u << 30) | ((uint32_t)disp & 0x3FFFFFFFu));
            } else {
                s64_put4(ctx->code.data + f.code_offset, (8u << 25) | (2u << 22) | ((uint32_t)disp & 0x3FFFFFu));
            }
        } else {
            uint64_t tgt = f.kind == S64_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == S64_FIX_DATA ? data_vaddr + f.target :
                           code_vaddr + (uint64_t)ctx->labels[f.target];
            s64_patch_adr64(ctx->code.data + f.code_offset, f.reg, tgt);
        }
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        S64DataFixup d = ctx->dfixups[i];
        uint64_t tgt = d.kind == S64_FIX_RODATA ? rodata_vaddr + d.target :
                       d.kind == S64_FIX_DATA ? data_vaddr + d.target :
                       code_vaddr + (uint64_t)ctx->labels[d.target];
        s64_put8(ctx->data.data + d.data_offset, tgt);
    }
}

TextBuffer s64_emit_library(S64Ctx *ctx, bool object, const char *shared_name, int *fn_ends) {
    Elf64Export *exports = malloc((size_t)(ctx->func_count + ctx->global_count + 1) * sizeof *exports);
    int exp_count = 0;
    for (int i = 0; i < ctx->func_count; i++) {
        if (!ctx->funcs[i].function->is_exported) { continue; }
        uint64_t start = (uint64_t)ctx->labels[ctx->funcs[i].label];
        exports[exp_count++] = (Elf64Export){ctx->funcs[i].function->name, start, (uint64_t)fn_ends[i] - start, true};
    }
    for (int i = 0; i < ctx->global_count; i++) {
        if (!ctx->globals[i].global->is_exported) { continue; }
        exports[exp_count++] = (Elf64Export){ctx->globals[i].global->name, ctx->globals[i].offset,
                                             (uint64_t)shape_size(ctx->globals[i].global->shape), false};
    }
    free(fn_ends);
    size_t ro_off = ctx->code.length;
    if (object) {
        for (int i = 0; i < ctx->fix_count; i++) {
            S64Fixup f = ctx->fixups[i];
            if (f.kind == S64_FIX_CALL || f.kind == S64_FIX_BA) {
                int64_t disp = ((int64_t)ctx->labels[f.target] - (int64_t)f.code_offset) >> 2;
                if (f.kind == S64_FIX_CALL) {
                    s64_put4(ctx->code.data + f.code_offset, (1u << 30) | ((uint32_t)disp & 0x3FFFFFFFu));
                } else {
                    s64_put4(ctx->code.data + f.code_offset, (8u << 25) | (2u << 22) | ((uint32_t)disp & 0x3FFFFFu));
                }
            }
        }
        if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
        TextBuffer out = emit_elf64_relocatable(43, 0, true, ctx->code.data, ctx->code.length,
                                                ctx->data.data, ctx->data.length, NULL, 0, exports, exp_count);
        free(exports);
        s64_free_ctx(ctx);
        return out;
    }
    uint64_t code_vaddr = 0, data_off = 0, data_vaddr = 0;
    elf64_shared_layout(ctx->code.length + ctx->rodata.length, shared_name, exports, exp_count,
                        &code_vaddr, &data_off, &data_vaddr);
    s64_patch_code(ctx, code_vaddr, code_vaddr + (uint64_t)ro_off, data_vaddr);
    if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
    TextBuffer out = emit_elf64_shared(43, 0, true, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports);
    s64_free_ctx(ctx);
    return out;
}

TextBuffer s64_emit_executable(S64Ctx *ctx) {
    uint64_t ro_off = S64_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t text_end = ro_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = S64_BASE + 0x1000ULL + data_off;
    s64_patch_code(ctx, S64_BASE + S64_CODE_OFF, S64_BASE + ro_off, data_vaddr);
    TextBuffer elf = {0};
    s64_b1(&elf, 0x7F); s64_b1(&elf, 'E'); s64_b1(&elf, 'L'); s64_b1(&elf, 'F');
    s64_b1(&elf, 2); s64_b1(&elf, 2); s64_b1(&elf, 1); s64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { s64_b1(&elf, 0); }
    s64_b2(&elf, 2); s64_b2(&elf, 43); s64_b4(&elf, 1);
    s64_b8(&elf, S64_BASE + S64_CODE_OFF); s64_b8(&elf, 64); s64_b8(&elf, 0);
    s64_b4(&elf, 0); s64_b2(&elf, 64); s64_b2(&elf, 56); s64_b2(&elf, has_data ? 3u : 2u);
    s64_b2(&elf, 64); s64_b2(&elf, 0); s64_b2(&elf, 0);
    s64_b4(&elf, 1); s64_b4(&elf, 5);
    s64_b8(&elf, 0); s64_b8(&elf, S64_BASE); s64_b8(&elf, S64_BASE);
    s64_b8(&elf, text_end); s64_b8(&elf, text_end); s64_b8(&elf, 0x1000ULL);
    if (has_data) {
        s64_b4(&elf, 1); s64_b4(&elf, 6);
        s64_b8(&elf, data_off); s64_b8(&elf, data_vaddr); s64_b8(&elf, data_vaddr);
        s64_b8(&elf, (uint64_t)ctx->data.length); s64_b8(&elf, (uint64_t)ctx->data.length); s64_b8(&elf, 0x1000ULL);
    }
    s64_b4(&elf, 0x6474E551u); s64_b4(&elf, 6);
    s64_b8(&elf, 0); s64_b8(&elf, 0); s64_b8(&elf, 0);
    s64_b8(&elf, 0); s64_b8(&elf, 0); s64_b8(&elf, 16);
    while (elf.length < S64_CODE_OFF) { s64_b1(&elf, 0); }
    text_append_bytes(&elf, ctx->code.data, ctx->code.length);
    if (ctx->rodata.length > 0) { text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length); }
    if (has_data) {
        while (elf.length < data_off) { s64_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }
    s64_free_ctx(ctx);
    return elf;
}
