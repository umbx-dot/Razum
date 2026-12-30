#include "codegen/elf64/s390x/s390_internal.h"

#include <stdlib.h>
#include <string.h>

static bool is_data_ptr_fix(S390FixKind k) {
    return k == S390_FIX_DATA_PTR_RODATA || k == S390_FIX_DATA_PTR_CODE || k == S390_FIX_DATA_PTR_DATA;
}

TextBuffer s390_emit_library(S390Ctx *ctx, bool object, const char *shared_name, int *fn_ends) {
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
        Elf64Rela *relas = malloc((size_t)(ctx->fix_count + 1) * sizeof *relas);
        int rela_count = 0;
        for (int i = 0; i < ctx->fix_count; i++) {
            S390Fixup f = ctx->fixups[i];
            if (is_data_ptr_fix(f.kind)) { continue; }
            if (f.kind == S390_FIX_LARL_DATA) {
                relas[rela_count++] = (Elf64Rela){(uint64_t)f.insn_offset + 2, 2u, 19u, (int64_t)f.target + 2};
            } else {
                int64_t pc = (int64_t)f.insn_offset;
                int64_t tgt = f.kind == S390_FIX_REL32_LABEL ? (int64_t)ctx->labels[f.target] :
                              (int64_t)(rodata_in_text + f.target);
                s390_put_be4(ctx->code.data + f.insn_offset + 2, (uint32_t)(int32_t)((tgt - pc) >> 1));
            }
        }
        if (ctx->rodata.length > 0) {
            text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length);
        }
        TextBuffer out = emit_elf64_relocatable(22, 0, true, ctx->code.data, ctx->code.length,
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
        S390Fixup f = ctx->fixups[i];
        if (is_data_ptr_fix(f.kind)) {
            uint64_t val = f.kind == S390_FIX_DATA_PTR_RODATA ? (rodata_vaddr + f.target) :
                           f.kind == S390_FIX_DATA_PTR_CODE ? (code_vaddr + (uint64_t)ctx->labels[f.target]) :
                           (data_vaddr + f.target);
            s390_put_be8(ctx->data.data + f.insn_offset, val);
            continue;
        }
        int64_t pc = (int64_t)(code_vaddr + f.insn_offset);
        int64_t tgt = f.kind == S390_FIX_REL32_LABEL ? (int64_t)(code_vaddr + (uint64_t)ctx->labels[f.target]) :
                      f.kind == S390_FIX_LARL_RODATA ? (int64_t)(rodata_vaddr + f.target) :
                      (int64_t)(data_vaddr + f.target);
        s390_put_be4(ctx->code.data + f.insn_offset + 2, (uint32_t)(int32_t)((tgt - pc) >> 1));
    }
    if (ctx->rodata.length > 0) {
        text_append_bytes(&ctx->code, ctx->rodata.data, ctx->rodata.length);
    }
    TextBuffer out = emit_elf64_shared(22, 0, true, shared_name, ctx->code.data, ctx->code.length,
                                       ctx->data.data, ctx->data.length, code_vaddr, data_off, data_vaddr,
                                       exports, exp_count);
    free(exports);
    free(ctx->code.data); free(ctx->rodata.data); free(ctx->data.data);
    free(ctx->fixups); free(ctx->labels); free(ctx->vars);
    return out;
}

TextBuffer s390_emit_executable(S390Ctx *ctx) {
    uint64_t rodata_off = S390_CODE_OFF + (uint64_t)ctx->code.length;
    uint64_t rodata_vaddr = S390_BASE + rodata_off;
    uint64_t text_end = rodata_off + (uint64_t)ctx->rodata.length;
    bool has_data = ctx->data.length > 0;
    uint64_t data_off = has_data ? ((text_end + 15ULL) & ~15ULL) : 0;
    uint64_t data_vaddr = S390_BASE + 0x1000ULL + data_off;

    for (int i = 0; i < ctx->fix_count; i++) {
        S390Fixup f = ctx->fixups[i];
        if (is_data_ptr_fix(f.kind)) {
            uint64_t val = f.kind == S390_FIX_DATA_PTR_RODATA ? (rodata_vaddr + f.target) :
                           f.kind == S390_FIX_DATA_PTR_CODE ? (S390_BASE + S390_CODE_OFF + (uint64_t)ctx->labels[f.target]) :
                           (data_vaddr + f.target);
            s390_put_be8(ctx->data.data + f.insn_offset, val);
            continue;
        }
        int64_t pc = (int64_t)(S390_BASE + S390_CODE_OFF + f.insn_offset);
        int64_t tgt = 0;
        if (f.kind == S390_FIX_REL32_LABEL) {
            tgt = (int64_t)(S390_BASE + S390_CODE_OFF + (uint64_t)ctx->labels[f.target]);
        } else if (f.kind == S390_FIX_LARL_RODATA) {
            tgt = (int64_t)(rodata_vaddr + f.target);
        } else {
            tgt = (int64_t)(data_vaddr + f.target);
        }
        s390_put_be4(ctx->code.data + f.insn_offset + 2, (uint32_t)(int32_t)((tgt - pc) >> 1));
    }

    TextBuffer elf = {0};
    uint16_t phnum = has_data ? 3u : 2u;
    s390_b1(&elf, 0x7F); s390_b1(&elf, 'E'); s390_b1(&elf, 'L'); s390_b1(&elf, 'F');
    s390_b1(&elf, 2); s390_b1(&elf, 2); s390_b1(&elf, 1); s390_b1(&elf, 0);
    for (int i = 0; i < 8; i++) { s390_b1(&elf, 0); }
    s390_be2(&elf, 2);
    s390_be2(&elf, 22);
    s390_be4(&elf, 1);
    s390_be8(&elf, S390_BASE + S390_CODE_OFF);
    s390_be8(&elf, 64);
    s390_be8(&elf, 0);
    s390_be4(&elf, 0);
    s390_be2(&elf, 64); s390_be2(&elf, 56); s390_be2(&elf, phnum);
    s390_be2(&elf, 64); s390_be2(&elf, 0); s390_be2(&elf, 0);

    s390_be4(&elf, 1); s390_be4(&elf, 5);
    s390_be8(&elf, 0); s390_be8(&elf, S390_BASE); s390_be8(&elf, S390_BASE);
    s390_be8(&elf, text_end); s390_be8(&elf, text_end); s390_be8(&elf, 0x1000ULL);

    if (has_data) {
        s390_be4(&elf, 1); s390_be4(&elf, 6);
        s390_be8(&elf, data_off); s390_be8(&elf, data_vaddr); s390_be8(&elf, data_vaddr);
        s390_be8(&elf, (uint64_t)ctx->data.length); s390_be8(&elf, (uint64_t)ctx->data.length); s390_be8(&elf, 0x1000ULL);
    }

    s390_be4(&elf, 0x6474E551u); s390_be4(&elf, 6);
    s390_be8(&elf, 0); s390_be8(&elf, 0); s390_be8(&elf, 0);
    s390_be8(&elf, 0); s390_be8(&elf, 0); s390_be8(&elf, 16);

    while (elf.length < S390_CODE_OFF) { s390_b1(&elf, 0); }
    text_append_bytes(&elf, ctx->code.data, ctx->code.length);
    if (ctx->rodata.length > 0) {
        text_append_bytes(&elf, ctx->rodata.data, ctx->rodata.length);
    }
    if (has_data) {
        while (elf.length < data_off) { s390_b1(&elf, 0); }
        text_append_bytes(&elf, ctx->data.data, ctx->data.length);
    }

    free(ctx->code.data); free(ctx->rodata.data); free(ctx->data.data);
    free(ctx->fixups); free(ctx->labels); free(ctx->vars);
    return elf;
}
