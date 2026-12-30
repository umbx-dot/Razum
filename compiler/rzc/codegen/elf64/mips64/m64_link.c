#include "codegen/elf64/mips64/m64_internal.h"

#include <stdlib.h>

static void m64_patch_adr64(char *dst, bool le, uint8_t rd, uint64_t val) {
    m64_put4(dst + 0, le, (0x0Fu << 26) | ((uint32_t)rd << 16) | (uint16_t)(val >> 48));
    m64_put4(dst + 4, le, (0x0Du << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | (uint16_t)(val >> 32));
    m64_put4(dst + 8, le, ((uint32_t)rd << 16) | ((uint32_t)rd << 11) | (16u << 6) | 0x38u);
    m64_put4(dst + 12, le, (0x0Du << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | (uint16_t)(val >> 16));
    m64_put4(dst + 16, le, ((uint32_t)rd << 16) | ((uint32_t)rd << 11) | (16u << 6) | 0x38u);
    m64_put4(dst + 20, le, (0x0Du << 26) | ((uint32_t)rd << 21) | ((uint32_t)rd << 16) | (uint16_t)val);
}

static void m64_patch_code(M64Ctx *ctx, uint64_t code_vaddr, uint64_t rodata_vaddr, uint64_t data_vaddr) {
    for (int i = 0; i < ctx->fix_count; i++) {
        M64Fixup f = ctx->fixups[i];
        if (f.kind == M64_FIX_JAL || f.kind == M64_FIX_J) {
            uint64_t tgt = code_vaddr + (uint64_t)ctx->labels[f.target];
            if (ctx->is_lib) {
                int64_t off = ((int64_t)tgt - (int64_t)(code_vaddr + f.code_offset + 4)) >> 2;
                if (off < -32768 || off > 32767) { ctx->has_error = true; return; }
                uint32_t base = f.kind == M64_FIX_JAL ? 0x04110000u : 0x10000000u;
                m64_put4(ctx->code.data + f.code_offset, ctx->le, base | ((uint32_t)off & 0xFFFFu));
            } else {
                uint32_t base = f.kind == M64_FIX_JAL ? 0x0C000000u : 0x08000000u;
                m64_put4(ctx->code.data + f.code_offset, ctx->le, base | ((uint32_t)(tgt >> 2) & 0x03FFFFFFu));
            }
        } else {
            uint64_t tgt = f.kind == M64_FIX_RODATA ? rodata_vaddr + f.target :
                           f.kind == M64_FIX_DATA ? data_vaddr + f.target :
                           code_vaddr + (uint64_t)ctx->labels[f.target];
            m64_patch_adr64(ctx->code.data + f.code_offset, ctx->le, f.reg, tgt);
        }
    }
    for (int i = 0; i < ctx->dfix_count; i++) {
        M64DataFixup d = ctx->dfixups[i];
        uint64_t tgt = d.kind == M64_FIX_RODATA ? rodata_vaddr + d.target :
                       d.kind == M64_FIX_DATA ? data_vaddr + d.target :
                       code_vaddr + (uint64_t)ctx->labels[d.target];
        m64_put8(ctx->data.data + d.data_offset, ctx->le, tgt);
    }
}

TextBuffer m64_emit_library(M64Ctx *ctx, bool object, const char *shared_name, int *fn_ends) {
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
            M64Fixup f = ctx->fixups[i];
            if (f.kind == M64_FIX_JAL || f.kind == M64_FIX_J) {
                int64_t off = ((int64_t)ctx->labels[f.target] - (int64_t)(f.code_offset + 4)) >> 2;
                uint32_t base = f.kind == M64_FIX_JAL ? 0x04110000u : 0x10000000u;
                m64_put4(ctx->code.data + f.code_offset, ctx->le, base | ((uint32_t)off & 0xFFFFu));
            }
        }
        if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
        TextBuffer out = emit_elf64_relocatable(8, 0x80000007u, !ctx->le, ctx->code.data, ctx->code.length,
                                                ctx->data.data, ctx->data.length, NULL, 0, exports, exp_count);
        free(exports);
        m64_free_ctx(ctx);
        return out;
    }
    uint64_t code_vaddr = 0, data_off = 0, data_vaddr = 0;
    elf64_shared_layout(ctx->code.length + ctx->rodata.length, shared_name, exports, exp_count,
                        &code_vaddr, &data_off, &data_vaddr);
    m64_patch_code(ctx, code_vaddr, code_vaddr + (uint64_t)ro_off, data_vaddr);
    if (ctx->rodata.length > 0) { text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length); }
    TextBuffer out = emit_elf64_shared(8, 0x80000007u, !ctx->le, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports);
    m64_free_ctx(ctx);
    return out;
}

TextBuffer m64_emit_executable(M64Ctx *ctx) {
    uint64_t ro_off = M64_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t text_end = ro_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = M64_BASE + 0x1000ULL + data_off;
    m64_patch_code(ctx, M64_BASE + M64_CODE_OFF, M64_BASE + ro_off, data_vaddr);
    TextBuffer elf = {0};
    bool le = ctx->le;
    m64_b1(&elf, 0x7F); m64_b1(&elf, 'E'); m64_b1(&elf, 'L'); m64_b1(&elf, 'F');
    m64_b1(&elf, 2); m64_b1(&elf, le ? 1 : 2); m64_b1(&elf, 1); m64_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { m64_b1(&elf, 0); }
    m64_b2(&elf, le, 2); m64_b2(&elf, le, 8); m64_b4(&elf, le, 1);
    m64_b8(&elf, le, M64_BASE + M64_CODE_OFF); m64_b8(&elf, le, 64); m64_b8(&elf, le, 0);
    m64_b4(&elf, le, 0x80000007u); m64_b2(&elf, le, 64); m64_b2(&elf, le, 56); m64_b2(&elf, le, has_data ? 3u : 2u);
    m64_b2(&elf, le, 64); m64_b2(&elf, le, 0); m64_b2(&elf, le, 0);
    m64_b4(&elf, le, 1); m64_b4(&elf, le, 5);
    m64_b8(&elf, le, 0); m64_b8(&elf, le, M64_BASE); m64_b8(&elf, le, M64_BASE);
    m64_b8(&elf, le, text_end); m64_b8(&elf, le, text_end); m64_b8(&elf, le, 0x1000ULL);
    if (has_data) {
        m64_b4(&elf, le, 1); m64_b4(&elf, le, 6);
        m64_b8(&elf, le, data_off); m64_b8(&elf, le, data_vaddr); m64_b8(&elf, le, data_vaddr);
        m64_b8(&elf, le, (uint64_t)ctx->data.length); m64_b8(&elf, le, (uint64_t)ctx->data.length); m64_b8(&elf, le, 0x1000ULL);
    }
    m64_b4(&elf, le, 0x6474E551u); m64_b4(&elf, le, 6);
    m64_b8(&elf, le, 0); m64_b8(&elf, le, 0); m64_b8(&elf, le, 0);
    m64_b8(&elf, le, 0); m64_b8(&elf, le, 0); m64_b8(&elf, le, 16);
    while (elf.length < M64_CODE_OFF) { m64_b1(&elf, 0); }
    text_append_bytes(&elf, ctx->code.data, ctx->code.length);
    if (ctx->rodata.length > 0) { text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length); }
    if (has_data) {
        while (elf.length < data_off) { m64_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }
    m64_free_ctx(ctx);
    return elf;
}
