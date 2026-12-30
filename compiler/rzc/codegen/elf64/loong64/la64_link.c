#include "codegen/elf64/loong64/la64_internal.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/elf64/elf64_lib_internal.h"

static void la64_patch_code(LA64Ctx *ctx, uint64_t code_vaddr, uint64_t rodata_vaddr, uint64_t data_vaddr) {
    for (int i = 0; i < ctx->fix_count; i++) {
        LA64Fixup f = ctx->fixups[i];
        if (f.kind == LA64_FIX_BL || f.kind == LA64_FIX_B) {
            int32_t offs = (ctx->labels[f.target] - (int32_t)f.code_offset) >> 2;
            uint32_t base = f.kind == LA64_FIX_BL ? 0x54000000u : 0x50000000u;
            la64_put4(ctx->code.data + f.code_offset,
                      base | (((uint32_t)offs & 0xFFFFu) << 10) | (((uint32_t)offs >> 16) & 0x3FFu));
        } else {
            uint64_t pc = code_vaddr + f.code_offset;
            uint64_t tgt = f.kind == LA64_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == LA64_FIX_DATA ? data_vaddr + f.target :
                           code_vaddr + (uint64_t)ctx->labels[f.target];
            uint64_t pdelta = ((tgt + 0x800ULL) & ~0xFFFULL) - (pc & ~0xFFFULL);
            la64_put4(ctx->code.data + f.code_offset, 0x1A000000u | ((uint32_t)((pdelta >> 12) & 0xFFFFFu) << 5) | f.reg);
            la64_put4(ctx->code.data + f.code_offset + 4, 0x02C00000u | ((uint32_t)(tgt & 0xFFFu) << 10) | ((uint32_t)f.reg << 5) | f.reg);
        }
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        LA64DataFixup d = ctx->dfixups[i];
        uint64_t tgt = d.kind == LA64_FIX_RODATA ? rodata_vaddr + d.target :
                       d.kind == LA64_FIX_DATA ? data_vaddr + d.target :
                       code_vaddr + (uint64_t)ctx->labels[d.target];
        la64_put8(ctx->data.data + d.data_offset, tgt);
    }
}

static TextBuffer la64_emit_obj_drelas(LA64Ctx *ctx, size_t ro_off, const Elf64Rela *trelas, int tcnt,
                                       const Elf64Export *exports, int ecnt) {
    TextBuffer strtab = {0}, rb = {0}, drb = {0}, symtab = {0}, elf = {0};
    elf64_b1(&strtab, 0);
    uint32_t *noffs = ecnt > 0 ? malloc((size_t)ecnt * sizeof *noffs) : NULL;
    for (int i = 0; i < ecnt; i++) {
        noffs[i] = (uint32_t)strtab.length;
        text_append_bytes(&strtab, exports[i].name, strlen(exports[i].name) + 1);
    }
    static const char shstr[] = "\0.text\0.data\0.rela.text\0.rela.data\0.symtab\0.strtab\0.shstrtab";
    for (int i = 0; i < tcnt; i++) {
        elf64_u64(&rb, false, trelas[i].offset);
        elf64_u64(&rb, false, ((uint64_t)trelas[i].sym_index << 32) | (uint64_t)trelas[i].type);
        elf64_u64(&rb, false, (uint64_t)trelas[i].addend);
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        LA64DataFixup d = ctx->dfixups[i];
        uint32_t sym = d.kind == LA64_FIX_DATA ? 2u : 1u;
        int64_t add = d.kind == LA64_FIX_DATA ? (int64_t)d.target :
                      d.kind == LA64_FIX_RODATA ? (int64_t)(ro_off + d.target) : (int64_t)ctx->labels[d.target];
        elf64_u64(&drb, false, d.data_offset);
        elf64_u64(&drb, false, ((uint64_t)sym << 32) | 2u);
        elf64_u64(&drb, false, (uint64_t)add);
    }
    elf64_emit_sym(&symtab, false, 0, 0, 0, 0, 0, 0);
    elf64_emit_sym(&symtab, false, 0, 0x03, 0, 1, 0, 0);
    elf64_emit_sym(&symtab, false, 0, 0x03, 0, 2, 0, 0);
    for (int i = 0; i < ecnt; i++) {
        elf64_emit_sym(&symtab, false, noffs[i], exports[i].is_function ? 0x12u : 0x11u,
                       0, exports[i].is_function ? 1u : 2u, exports[i].value, exports[i].size);
    }
    uint64_t toff = 64, doff = (toff + ctx->code.length + 7ULL) & ~7ULL;
    uint64_t roff = (doff + ctx->data.length + 7ULL) & ~7ULL;
    uint64_t droff = (roff + rb.length + 7ULL) & ~7ULL;
    uint64_t soff = (droff + drb.length + 7ULL) & ~7ULL;
    uint64_t stroff = soff + symtab.length, shstroff = stroff + strtab.length;
    uint64_t shdroff = (shstroff + sizeof(shstr) + 7ULL) & ~7ULL;
    elf64_b1(&elf, 0x7F); elf64_b1(&elf, 'E'); elf64_b1(&elf, 'L'); elf64_b1(&elf, 'F');
    elf64_b1(&elf, 2); elf64_b1(&elf, 1); elf64_b1(&elf, 1); elf64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { elf64_b1(&elf, 0); }
    elf64_u16(&elf, false, 1); elf64_u16(&elf, false, 258); elf64_u32(&elf, false, 1);
    elf64_u64(&elf, false, 0); elf64_u64(&elf, false, 0); elf64_u64(&elf, false, shdroff);
    elf64_u32(&elf, false, 0x43u); elf64_u16(&elf, false, 64); elf64_u16(&elf, false, 0);
    elf64_u16(&elf, false, 0); elf64_u16(&elf, false, 64); elf64_u16(&elf, false, 8); elf64_u16(&elf, false, 7);
    if (ctx->code.length > 0) { text_append_bytes(&elf, ctx->code.data, ctx->code.length); }
    while (elf.length < doff) { elf64_b1(&elf, 0); }
    if (ctx->data.length > 0) { text_append_bytes(&elf, ctx->data.data, ctx->data.length); }
    while (elf.length < roff) { elf64_b1(&elf, 0); }
    if (rb.length > 0) { text_append_bytes(&elf, rb.data, rb.length); }
    while (elf.length < droff) { elf64_b1(&elf, 0); }
    if (drb.length > 0) { text_append_bytes(&elf, drb.data, drb.length); }
    while (elf.length < soff) { elf64_b1(&elf, 0); }
    text_append_bytes(&elf, symtab.data, symtab.length);
    text_append_bytes(&elf, strtab.data, strtab.length);
    text_append_bytes(&elf, shstr, sizeof(shstr));
    while (elf.length < shdroff) { elf64_b1(&elf, 0); }
    elf64_emit_shdr(&elf, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    elf64_emit_shdr(&elf, false, 1, 1, 6, 0, toff, ctx->code.length, 0, 0, 16, 0);
    elf64_emit_shdr(&elf, false, 7, 1, 3, 0, doff, ctx->data.length, 0, 0, 8, 0);
    elf64_emit_shdr(&elf, false, 13, 4, 0x40, 0, roff, rb.length, 5, 1, 8, 24);
    elf64_emit_shdr(&elf, false, 24, 4, 0x40, 0, droff, drb.length, 5, 2, 8, 24);
    elf64_emit_shdr(&elf, false, 35, 2, 0, 0, soff, symtab.length, 6, 3, 8, 24);
    elf64_emit_shdr(&elf, false, 43, 3, 0, 0, stroff, strtab.length, 0, 0, 1, 0);
    elf64_emit_shdr(&elf, false, 51, 3, 0, 0, shstroff, sizeof(shstr), 0, 0, 1, 0);
    free(noffs); free(strtab.data); free(rb.data); free(drb.data); free(symtab.data);
    return elf;
}

TextBuffer la64_emit_library(LA64Ctx *ctx, bool object, const char *shared_name, int *fn_ends) {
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
                              f.kind == LA64_FIX_RODATA ? (int64_t)(ro_off + f.target) : (int64_t)ctx->labels[f.target];
                relas[rela_count++] = (Elf64Rela){f.code_offset, sym, 71u, add};
                relas[rela_count++] = (Elf64Rela){f.code_offset + 4, sym, 72u, add};
            }
        }
        if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
        TextBuffer out = ctx->dfix_count > 0 ?
            la64_emit_obj_drelas(ctx, ro_off, relas, rela_count, exports, exp_count) :
            emit_elf64_relocatable(258, 0x43u, false, ctx->code.data, ctx->code.length,
                                   ctx->data.data, ctx->data.length, relas, rela_count, exports, exp_count);
        free(relas); free(exports); la64_free_ctx(ctx);
        return out;
    }
    uint64_t code_vaddr = 0, data_off = 0, data_vaddr = 0;
    elf64_shared_layout(ctx->code.length + ctx->rodata.length, shared_name, exports, exp_count,
                        &code_vaddr, &data_off, &data_vaddr);
    la64_patch_code(ctx, code_vaddr, code_vaddr + (uint64_t)ro_off, data_vaddr);
    if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
    TextBuffer out = emit_elf64_shared(258, 0x43u, false, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports); la64_free_ctx(ctx);
    return out;
}

TextBuffer la64_emit_executable(LA64Ctx *ctx) {
    uint64_t ro_off = LA64_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t text_end = ro_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = LA64_BASE + 0x1000ULL + data_off;
    la64_patch_code(ctx, LA64_BASE + LA64_CODE_OFF, LA64_BASE + ro_off, data_vaddr);
    TextBuffer elf = {0};
    la64_b4(&elf, 0x464C457Fu);
    la64_b1(&elf, 2); la64_b1(&elf, 1); la64_b1(&elf, 1); la64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { la64_b1(&elf, 0); }
    la64_b2(&elf, 2); la64_b2(&elf, 258); la64_b4(&elf, 1);
    la64_b8(&elf, LA64_BASE + LA64_CODE_OFF); la64_b8(&elf, 64); la64_b8(&elf, 0);
    la64_b4(&elf, 0x43u); la64_b2(&elf, 64); la64_b2(&elf, 56); la64_b2(&elf, has_data ? 3u : 2u);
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
    if (ctx->rodata.length > 0) { text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length); }
    if (has_data) {
        while (elf.length < data_off) { la64_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }
    la64_free_ctx(ctx);
    return elf;
}
