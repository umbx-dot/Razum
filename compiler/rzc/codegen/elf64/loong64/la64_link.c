#include "codegen/elf64/loong64/la64_internal.h"

#include <stdlib.h>

TextBuffer la64_emit_library(LA64Ctx *ctx, bool object, const char *shared_name, int *fn_ends) {
    int exp_cap = ctx->func_count + ctx->global_count + 1;
    Elf64Export *exports = malloc((size_t)exp_cap * sizeof *exports);
    int exp_count = 0;
    for (int i = 0; i < ctx->func_count; i++) {
        if (!ctx->funcs[i].function->is_exported) { continue; }
        uint64_t start = (uint64_t)ctx->labels[ctx->funcs[i].label];
        uint64_t end = (uint64_t)fn_ends[i];
        exports[exp_count++] = (Elf64Export){ctx->funcs[i].function->name, start, end - start, true};
    }
    for (int i = 0; i < ctx->global_count; i++) {
        if (!ctx->globals[i].global->is_exported) { continue; }
        exports[exp_count++] = (Elf64Export){ctx->globals[i].global->name, ctx->globals[i].offset,
                                             (uint64_t)shape_size(ctx->globals[i].global->shape), false};
    }
    free(fn_ends);

    size_t rodata_in_text = ctx->code.length;
    if (object) {
        Elf64Rela *relas = malloc((size_t)(ctx->fix_count * 2 + 1) * sizeof *relas);
        int rela_count = 0;
        for (int i = 0; i < ctx->fix_count; i++) {
            LA64Fixup f = ctx->fixups[i];
            if (f.kind == LA64_FIX_BL || f.kind == LA64_FIX_B) {
                int32_t offs = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
                uint32_t base = f.kind == LA64_FIX_BL ? 0x54000000u : 0x50000000u;
                la64_put4(ctx->code.data + f.code_offset, base | (((uint32_t)offs & 0xFFFFu) << 10) | (((uint32_t)offs >> 16) & 0x3FFu));
            } else {
                uint32_t sym = f.kind == LA64_FIX_DATA ? 2u : 1u;
                int64_t add = f.kind == LA64_FIX_DATA ? (int64_t)f.target :
                              f.kind == LA64_FIX_RODATA ? (int64_t)(rodata_in_text + f.target) :
                              (int64_t)ctx->labels[f.target];
                relas[rela_count++] = (Elf64Rela){f.code_offset, sym, 71u, add};
                relas[rela_count++] = (Elf64Rela){f.code_offset + 4, sym, 72u, add};
            }
        }
        if (ctx->rodata.length > 0) {
            text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length);
        }
        TextBuffer out = emit_elf64_relocatable(258, 0x43u, false, ctx->code.data, ctx->code.length,
                                                ctx->data.data, ctx->data.length, relas, rela_count,
                                                exports, exp_count);
        free(relas);
        free(exports);
        free(ctx->code.data); free(ctx->rodata.data); free(ctx->data.data);
        free(ctx->fixups); free(ctx->labels); free(ctx->vars);
        return out;
    }

    size_t total_text_len = ctx->code.length + ctx->rodata.length;
    uint64_t code_vaddr = 0;
    uint64_t data_off = 0;
    uint64_t data_vaddr = 0;
    elf64_shared_layout(total_text_len, shared_name, exports, exp_count, &code_vaddr, &data_off, &data_vaddr);
    uint64_t rodata_vaddr = code_vaddr + (uint64_t)rodata_in_text;
    for (int i = 0; i < ctx->fix_count; i++) {
        LA64Fixup f = ctx->fixups[i];
        if (f.kind == LA64_FIX_BL || f.kind == LA64_FIX_B) {
            int32_t offs = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
            uint32_t base = f.kind == LA64_FIX_BL ? 0x54000000u : 0x50000000u;
            la64_put4(ctx->code.data + f.code_offset, base | (((uint32_t)offs & 0xFFFFu) << 10) | (((uint32_t)offs >> 16) & 0x3FFu));
        } else {
            uint64_t pc = code_vaddr + f.code_offset;
            uint64_t tgt = f.kind == LA64_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == LA64_FIX_DATA ? data_vaddr + f.target :
                           code_vaddr + (uint64_t)ctx->labels[f.target];
            uint64_t hi_page = (tgt + 0x800ULL) & ~0xFFFULL;
            uint64_t pdelta = hi_page - (pc & ~0xFFFULL);
            uint32_t hi20 = (uint32_t)((pdelta >> 12) & 0xFFFFFu);
            uint32_t lo12 = (uint32_t)(tgt & 0xFFFu);
            la64_put4(ctx->code.data + f.code_offset, 0x1A000000u | (hi20 << 5) | f.reg);
            la64_put4(ctx->code.data + f.code_offset + 4, 0x02C00000u | (lo12 << 10) | ((uint32_t)f.reg << 5) | f.reg);
        }
    }
    if (ctx->rodata.length > 0) {
        text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length);
    }
    TextBuffer out = emit_elf64_shared(258, 0x43u, false, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports);
    free(ctx->code.data); free(ctx->rodata.data); free(ctx->data.data);
    free(ctx->fixups); free(ctx->labels); free(ctx->vars);
    return out;
}

TextBuffer la64_emit_executable(LA64Ctx *ctx) {
    uint64_t rodata_off = LA64_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t rodata_vaddr = LA64_BASE + rodata_off;
    uint64_t text_end = rodata_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = LA64_BASE + 0x1000ULL + data_off;

    for (int i = 0; i < ctx->fix_count; i++) {
        LA64Fixup f = ctx->fixups[i];
        if (f.kind == LA64_FIX_BL || f.kind == LA64_FIX_B) {
            int32_t offs = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
            uint32_t base = f.kind == LA64_FIX_BL ? 0x54000000u : 0x50000000u;
            la64_put4(ctx->code.data + f.code_offset, base | (((uint32_t)offs & 0xFFFFu) << 10) | (((uint32_t)offs >> 16) & 0x3FFu));
        } else if (f.kind == LA64_FIX_RODATA || f.kind == LA64_FIX_DATA || f.kind == LA64_FIX_CODE) {
            uint64_t pc = LA64_BASE + LA64_CODE_OFF + f.code_offset;
            uint64_t tgt = f.kind == LA64_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == LA64_FIX_DATA ? data_vaddr + f.target :
                           LA64_BASE + LA64_CODE_OFF + (uint64_t)ctx->labels[f.target];
            uint64_t hi_page = (tgt + 0x800ULL) & ~0xFFFULL;
            uint64_t pdelta = hi_page - (pc & ~0xFFFULL);
            uint32_t hi20 = (uint32_t)((pdelta >> 12) & 0xFFFFFu);
            uint32_t lo12 = (uint32_t)(tgt & 0xFFFu);
            la64_put4(ctx->code.data + f.code_offset, 0x1A000000u | (hi20 << 5) | f.reg);
            la64_put4(ctx->code.data + f.code_offset + 4, 0x02C00000u | (lo12 << 10) | ((uint32_t)f.reg << 5) | f.reg);
        }
    }

    TextBuffer elf = {0};
    uint16_t phnum = has_data ? 3u : 2u;
    la64_b4(&elf, 0x464C457Fu);
    la64_b1(&elf, 2); la64_b1(&elf, 1); la64_b1(&elf, 1); la64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { la64_b1(&elf, 0); }
    la64_b2(&elf, 2);
    la64_b2(&elf, 258);
    la64_b4(&elf, 1);
    la64_b8(&elf, LA64_BASE + LA64_CODE_OFF);
    la64_b8(&elf, 64);
    la64_b8(&elf, 0);
    la64_b4(&elf, 0x43u);
    la64_b2(&elf, 64); la64_b2(&elf, 56); la64_b2(&elf, phnum);
    la64_b2(&elf, 64); la64_b2(&elf, 0); la64_b2(&elf, 0);

    la64_b4(&elf, 1); la64_b4(&elf, 5);
    la64_b8(&elf, 0); la64_b8(&elf, LA64_BASE); la64_b8(&elf, LA64_BASE);
    la64_b8(&elf, text_end); la64_b8(&elf, text_end); la64_b8(&elf, 0x1000ULL);

    if (has_data) {
        la64_b4(&elf, 1); la64_b4(&elf, 6);
        la64_b8(&elf, data_off); la64_b8(&elf, data_vaddr); la64_b8(&elf, data_vaddr);
        la64_b8(&elf, (uint64_t)ctx->data.length); la64_b8(&elf, (uint64_t)ctx->data.length); la64_b8(&elf, 0x1000ULL);
    }

    la64_b4(&elf, 0x6474E551u); la64_b4(&elf, 6);
    la64_b8(&elf, 0); la64_b8(&elf, 0); la64_b8(&elf, 0);
    la64_b8(&elf, 0); la64_b8(&elf, 0); la64_b8(&elf, 16);

    while (elf.length < LA64_CODE_OFF) { la64_b1(&elf, 0); }
    text_append_bytes(&elf, ctx->code.data, ctx->code.length);
    if (ctx->rodata.length > 0) {
        text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length);
    }
    if (has_data) {
        while (elf.length < data_off) { la64_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }

    free(ctx->code.data); free(ctx->rodata.data); free(ctx->data.data);
    free(ctx->fixups); free(ctx->labels); free(ctx->vars);
    return elf;
}
