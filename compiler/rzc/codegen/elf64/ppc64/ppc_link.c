#include "codegen/elf64/ppc64/ppc_internal.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/elf64/elf64_lib_internal.h"

static void ppc_patch_code(PPCCtx *ctx, uint64_t code_vaddr, uint64_t rodata_vaddr, uint64_t data_vaddr) {
    bool le = ctx->little_endian;
    for (int i = 0; i < ctx->fix_count; i++) {
        PPCFixup f = ctx->fixups[i];
        if (f.kind == PPC_FIX_BL || f.kind == PPC_FIX_B) {
            int32_t delta = ctx->labels[f.target] - (int32_t)f.code_offset;
            uint32_t base = f.kind == PPC_FIX_BL ? ((18u << 26) | 1u) : (18u << 26);
            ppc_put4(ctx->code.data + f.code_offset, le, base | ((uint32_t)delta & 0x03FFFFFCu));
        } else {
            uint64_t tgt = f.kind == PPC_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == PPC_FIX_DATA ? data_vaddr + f.target :
                           code_vaddr + (uint64_t)ctx->labels[f.target];
            uint32_t rd = f.reg;
            ppc_put4(ctx->code.data + f.code_offset, le, (15u << 26) | (rd << 21) | ((uint32_t)(tgt >> 48) & 0xFFFFu));
            ppc_put4(ctx->code.data + f.code_offset + 4, le, (24u << 26) | (rd << 21) | (rd << 16) | ((uint32_t)(tgt >> 32) & 0xFFFFu));
            ppc_put4(ctx->code.data + f.code_offset + 8, le, (30u << 26) | (rd << 21) | (rd << 16) | (31u << 6) | 6u);
            ppc_put4(ctx->code.data + f.code_offset + 12, le, (25u << 26) | (rd << 21) | (rd << 16) | ((uint32_t)(tgt >> 16) & 0xFFFFu));
            ppc_put4(ctx->code.data + f.code_offset + 16, le, (24u << 26) | (rd << 21) | (rd << 16) | ((uint32_t)tgt & 0xFFFFu));
        }
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        PPCDataFixup d = ctx->dfixups[i];
        uint64_t tgt = d.kind == PPC_FIX_RODATA ? rodata_vaddr + d.target :
                       d.kind == PPC_FIX_DATA ? data_vaddr + d.target :
                       code_vaddr + (uint64_t)ctx->labels[d.target];
        ppc_put8(ctx->data.data + d.data_offset, le, tgt);
    }
}

static TextBuffer ppc_emit_obj_drelas(PPCCtx *ctx, size_t ro_off, const Elf64Rela *trelas, int tcnt,
                                      const Elf64Export *exports, int ecnt) {
    bool le = ctx->little_endian;
    bool be = !le;
    TextBuffer strtab = {0}, rb = {0}, drb = {0}, symtab = {0}, elf = {0};
    elf64_b1(&strtab, 0);
    uint32_t *noffs = ecnt > 0 ? malloc((size_t)ecnt * sizeof *noffs) : NULL;
    for (int i = 0; i < ecnt; i++) {
        noffs[i] = (uint32_t)strtab.length;
        text_append_bytes(&strtab, exports[i].name, strlen(exports[i].name) + 1);
    }
    static const char shstr[] = "\0.text\0.data\0.rela.text\0.rela.data\0.symtab\0.strtab\0.shstrtab";
    for (int i = 0; i < tcnt; i++) {
        elf64_u64(&rb, be, trelas[i].offset);
        elf64_u64(&rb, be, ((uint64_t)trelas[i].sym_index << 32) | (uint64_t)trelas[i].type);
        elf64_u64(&rb, be, (uint64_t)trelas[i].addend);
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        PPCDataFixup d = ctx->dfixups[i];
        uint32_t sym = d.kind == PPC_FIX_DATA ? 2u : 1u;
        int64_t add = d.kind == PPC_FIX_DATA ? (int64_t)d.target :
                      d.kind == PPC_FIX_RODATA ? (int64_t)(ro_off + d.target) : (int64_t)ctx->labels[d.target];
        elf64_u64(&drb, be, d.data_offset);
        elf64_u64(&drb, be, ((uint64_t)sym << 32) | 38u);
        elf64_u64(&drb, be, (uint64_t)add);
    }
    elf64_emit_sym(&symtab, be, 0, 0, 0, 0, 0, 0);
    elf64_emit_sym(&symtab, be, 0, 0x03, 0, 1, 0, 0);
    elf64_emit_sym(&symtab, be, 0, 0x03, 0, 2, 0, 0);
    for (int i = 0; i < ecnt; i++) {
        elf64_emit_sym(&symtab, be, noffs[i], exports[i].is_function ? 0x12u : 0x11u,
                       0, exports[i].is_function ? 1u : 2u, exports[i].value, exports[i].size);
    }
    uint64_t toff = 64, doff = (toff + ctx->code.length + 7ULL) & ~7ULL;
    uint64_t roff = (doff + ctx->data.length + 7ULL) & ~7ULL;
    uint64_t droff = (roff + rb.length + 7ULL) & ~7ULL;
    uint64_t soff = (droff + drb.length + 7ULL) & ~7ULL;
    uint64_t stroff = soff + symtab.length, shstroff = stroff + strtab.length;
    uint64_t shdroff = (shstroff + sizeof(shstr) + 7ULL) & ~7ULL;
    elf64_b1(&elf, 0x7F); elf64_b1(&elf, 'E'); elf64_b1(&elf, 'L'); elf64_b1(&elf, 'F');
    elf64_b1(&elf, 2); elf64_b1(&elf, le ? 1 : 2); elf64_b1(&elf, 1); elf64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { elf64_b1(&elf, 0); }
    elf64_u16(&elf, be, 1); elf64_u16(&elf, be, 21); elf64_u32(&elf, be, 1);
    elf64_u64(&elf, be, 0); elf64_u64(&elf, be, 0); elf64_u64(&elf, be, shdroff);
    elf64_u32(&elf, be, 2u); elf64_u16(&elf, be, 64); elf64_u16(&elf, be, 0);
    elf64_u16(&elf, be, 0); elf64_u16(&elf, be, 64); elf64_u16(&elf, be, 8); elf64_u16(&elf, be, 7);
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
    elf64_emit_shdr(&elf, be, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    elf64_emit_shdr(&elf, be, 1, 1, 6, 0, toff, ctx->code.length, 0, 0, 16, 0);
    elf64_emit_shdr(&elf, be, 7, 1, 3, 0, doff, ctx->data.length, 0, 0, 8, 0);
    elf64_emit_shdr(&elf, be, 13, 4, 0x40, 0, roff, rb.length, 5, 1, 8, 24);
    elf64_emit_shdr(&elf, be, 24, 4, 0x40, 0, droff, drb.length, 5, 2, 8, 24);
    elf64_emit_shdr(&elf, be, 35, 2, 0, 0, soff, symtab.length, 6, 3, 8, 24);
    elf64_emit_shdr(&elf, be, 43, 3, 0, 0, stroff, strtab.length, 0, 0, 1, 0);
    elf64_emit_shdr(&elf, be, 51, 3, 0, 0, shstroff, sizeof(shstr), 0, 0, 1, 0);
    free(noffs); free(strtab.data); free(rb.data); free(drb.data); free(symtab.data);
    return elf;
}

TextBuffer ppc_emit_library(PPCCtx *ctx, bool object, const char *shared_name, int *fn_ends) {
    bool le = ctx->little_endian;
    bool be = !le;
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
        Elf64Rela *relas = malloc((size_t)(ctx->fix_count * 4 + 1) * sizeof *relas);
        int rela_count = 0;
        uint64_t imm_off = le ? 0ULL : 2ULL;
        for (int i = 0; i < ctx->fix_count; i++) {
            PPCFixup f = ctx->fixups[i];
            if (f.kind == PPC_FIX_BL || f.kind == PPC_FIX_B) {
                int32_t delta = ctx->labels[f.target] - (int32_t)f.code_offset;
                uint32_t base = f.kind == PPC_FIX_BL ? ((18u << 26) | 1u) : (18u << 26);
                ppc_put4(ctx->code.data + f.code_offset, le, base | ((uint32_t)delta & 0x03FFFFFCu));
            } else {
                uint32_t sym = f.kind == PPC_FIX_DATA ? 2u : 1u;
                int64_t add = f.kind == PPC_FIX_DATA ? (int64_t)f.target :
                              f.kind == PPC_FIX_RODATA ? (int64_t)(ro_off + f.target) : (int64_t)ctx->labels[f.target];
                relas[rela_count++] = (Elf64Rela){f.code_offset + imm_off, sym, 41u, add};
                relas[rela_count++] = (Elf64Rela){f.code_offset + 4 + imm_off, sym, 39u, add};
                relas[rela_count++] = (Elf64Rela){f.code_offset + 12 + imm_off, sym, 5u, add};
                relas[rela_count++] = (Elf64Rela){f.code_offset + 16 + imm_off, sym, 4u, add};
            }
        }
        if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
        TextBuffer out = ctx->dfix_count > 0 ?
            ppc_emit_obj_drelas(ctx, ro_off, relas, rela_count, exports, exp_count) :
            emit_elf64_relocatable(21, 2u, be, ctx->code.data, ctx->code.length,
                                   ctx->data.data, ctx->data.length, relas, rela_count, exports, exp_count);
        free(relas); free(exports); ppc_free_ctx(ctx);
        return out;
    }
    uint64_t code_vaddr = 0, data_off = 0, data_vaddr = 0;
    elf64_shared_layout(ctx->code.length + ctx->rodata.length, shared_name, exports, exp_count,
                        &code_vaddr, &data_off, &data_vaddr);
    ppc_patch_code(ctx, code_vaddr, code_vaddr + (uint64_t)ro_off, data_vaddr);
    if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
    TextBuffer out = emit_elf64_shared(21, 2u, be, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports); ppc_free_ctx(ctx);
    return out;
}

TextBuffer ppc_emit_executable(PPCCtx *ctx) {
    bool le = ctx->little_endian;
    uint64_t ro_off = PPC_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t text_end = ro_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = PPC_BASE + 0x10000ULL + data_off;
    ppc_patch_code(ctx, PPC_BASE + PPC_CODE_OFF, PPC_BASE + ro_off, data_vaddr);
    TextBuffer elf = {0};
    ppc_b1(&elf, 0x7F); ppc_b1(&elf, 'E'); ppc_b1(&elf, 'L'); ppc_b1(&elf, 'F');
    ppc_b1(&elf, 2); ppc_b1(&elf, le ? 1 : 2); ppc_b1(&elf, 1); ppc_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { ppc_b1(&elf, 0); }
    ppc_b2(&elf, le, 2); ppc_b2(&elf, le, 21); ppc_b4(&elf, le, 1);
    ppc_b8(&elf, le, PPC_BASE + PPC_CODE_OFF); ppc_b8(&elf, le, 64); ppc_b8(&elf, le, 0);
    ppc_b4(&elf, le, 2u); ppc_b2(&elf, le, 64); ppc_b2(&elf, le, 56); ppc_b2(&elf, le, has_data ? 3u : 2u);
    ppc_b2(&elf, le, 64); ppc_b2(&elf, le, 0); ppc_b2(&elf, le, 0);
    ppc_b4(&elf, le, 1); ppc_b4(&elf, le, 5);
    ppc_b8(&elf, le, 0); ppc_b8(&elf, le, PPC_BASE); ppc_b8(&elf, le, PPC_BASE);
    ppc_b8(&elf, le, text_end); ppc_b8(&elf, le, text_end); ppc_b8(&elf, le, 0x10000ULL);
    if (has_data) {
        ppc_b4(&elf, le, 1); ppc_b4(&elf, le, 6);
        ppc_b8(&elf, le, data_off); ppc_b8(&elf, le, data_vaddr); ppc_b8(&elf, le, data_vaddr);
        ppc_b8(&elf, le, (uint64_t)ctx->data.length); ppc_b8(&elf, le, (uint64_t)ctx->data.length); ppc_b8(&elf, le, 0x10000ULL);
    }
    ppc_b4(&elf, le, 0x6474E551u); ppc_b4(&elf, le, 6);
    ppc_b8(&elf, le, 0); ppc_b8(&elf, le, 0); ppc_b8(&elf, le, 0);
    ppc_b8(&elf, le, 0); ppc_b8(&elf, le, 0); ppc_b8(&elf, le, 16);
    while (elf.length < PPC_CODE_OFF) { ppc_b1(&elf, 0); }
    text_append_bytes(&elf, ctx->code.data, ctx->code.length);
    if (ctx->rodata.length > 0) { text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length); }
    if (has_data) {
        while (elf.length < data_off) { ppc_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }
    ppc_free_ctx(ctx);
    return elf;
}
