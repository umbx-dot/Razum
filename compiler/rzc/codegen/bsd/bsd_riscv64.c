#include "codegen/bsd/bsd.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "codegen/internal/internal.h"
#include "codegen/internal/internal_peephole.h"
#include "common/arena.h"
#include "common/diagnostics.h"

void bsd_riscv64_emit_stubs(InternalProgram *program);
void bsd_riscv64_entry(InternalProgram *program, int main_label, bool void_main);
void bsd_riscv64_runtime(InternalProgram *program);

static void patch_riscv64_got_stub(uint8_t *text_buf, uint64_t stub_rva, uint64_t slot_rva) {
    int64_t diff = (int64_t)slot_rva - (int64_t)stub_rva;
    int32_t hi = (int32_t)((diff + 0x800) >> 12);
    int32_t lo = (int32_t)(diff - ((int64_t)hi << 12));
    bsd_w32(text_buf + 0, 0x00000317u | ((uint32_t)hi << 12));
    bsd_w32(text_buf + 4, 0x00033303u | ((uint32_t)(lo & 0xfff) << 20));
    bsd_w32(text_buf + 8, 0x00030067u);
}

typedef struct {
    const char *name;
    int label;
    bool is_global;
    bool zero_fill;
    uint32_t offset;
} Riscv64ExportRec;

static TextBuffer build_bsd_riscv64_elf(const InternalProgram *lowered, Target target, const char *shared_name,
                                        const uint8_t *elf, size_t elf_len, const int32_t *positions,
                                        const Riscv64ExportRec *exps, size_t exp_count) {
    const uint64_t page = 0x1000u;
    const uint64_t elf_base = UINT64_C(0x400000);
    uint64_t phoff = bsd_rd64(elf + 32u);
    uint32_t e_flags = bsd_rd32(elf + 48u);
    uint16_t phnum = bsd_rd16(elf + 56u);
    uint64_t entry_elf = bsd_rd64(elf + 24u) - elf_base;
    uint64_t text_filesz = 0, data_off = 0, data_vaddr = 0, data_filesz = 0, data_memsz = 0;
    bool has_data = false;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 56u;
        if (bsd_rd32(ph) != 1u) { continue; }
        if ((bsd_rd32(ph + 4) & 1u) != 0) {
            text_filesz = bsd_rd64(ph + 32u);
        } else {
            has_data = true;
            data_off = bsd_rd64(ph + 8u);
            data_vaddr = bsd_rd64(ph + 16u) - elf_base;
            data_filesz = bsd_rd64(ph + 32u);
            data_memsz = bsd_rd64(ph + 40u);
        }
    }
    if (text_filesz > elf_len) { text_filesz = elf_len; }
    uint8_t *text_copy = arena_alloc((size_t)text_filesz);
    memcpy(text_copy, elf, (size_t)text_filesz);
    uint64_t text_seg_size = has_data ? ((page + data_vaddr) & ~(page - 1u))
                                      : bsd_align_up(page + text_filesz, page);
    if (text_seg_size < page + text_filesz) {
        return (TextBuffer){0};
    }
    uint64_t data_rva = text_seg_size;
    uint64_t pad = has_data ? (page + data_vaddr) - data_rva : 0u;
    uint64_t got_rel = bsd_align_up(pad + data_memsz, 8u);
    size_t import_count = (size_t)lowered->darwin_imports.count;
    uint64_t got_rva = data_rva + got_rel;
    size_t data_seg_size = (size_t)bsd_align_up(got_rel + import_count * 8u, page);
    uint8_t *data_buf = arena_alloc(data_seg_size);
    memset(data_buf, 0, data_seg_size);
    if (has_data && data_filesz > 0) {
        memcpy(data_buf + pad, elf + data_off, (size_t)data_filesz);
    }
    const char **import_names = import_count > 0 ? arena_alloc(import_count * sizeof *import_names) : NULL;
    size_t rebase_count = lowered->arm64_pointer_fixups.length / sizeof(uint64_t);
    size_t total_relocs = import_count + rebase_count;
    BsdReloc *relocs = total_relocs > 0 ? arena_alloc(total_relocs * sizeof *relocs) : NULL;
    size_t f = 0;
    const uint64_t *raw_fixups = (const uint64_t *)lowered->arm64_pointer_fixups.data;
    for (size_t i = 0; i < rebase_count; i++) {
        uint32_t site = (uint32_t)raw_fixups[i];
        uint64_t val = bsd_rd64(data_buf + pad + site);
        relocs[f++] = (BsdReloc){.rva = data_rva + pad + site, .value = page + (val - elf_base), .is_bind = false};
    }
    for (size_t i = 0; i < import_count; i++) {
        const DarwinArm64Import *imp = LIST_AT(lowered->darwin_imports, DarwinArm64Import, (int)i);
        import_names[i] = imp->symbol;
        uint64_t elf_stub_off = entry_elf + (uint64_t)(positions[imp->label] - 1) * 4u;
        uint64_t slot_rva = got_rva + i * 8u;
        patch_riscv64_got_stub(text_copy + elf_stub_off, page + elf_stub_off, slot_rva);
        relocs[f++] = (BsdReloc){.rva = slot_rva, .value = i, .is_bind = true};
    }
    BsdExport *exports = exp_count > 0 ? arena_alloc(exp_count * sizeof *exports) : NULL;
    uint64_t zero_rva = data_vaddr + bsd_align_up(data_filesz, 16u);
    for (size_t i = 0; i < exp_count; i++) {
        if (exps[i].is_global) {
            uint64_t rva = page + (exps[i].zero_fill ? zero_rva : data_vaddr) + exps[i].offset;
            exports[i] = (BsdExport){.name = exps[i].name, .rva = rva, .section = 2u};
        } else {
            uint64_t rva = page + entry_elf + (uint64_t)(positions[exps[i].label] - 1) * 4u;
            exports[i] = (BsdExport){.name = exps[i].name, .rva = rva, .section = 1u};
        }
    }
    const char **extra = NULL;
    size_t extra_count = 0u;
    if (lowered->functions.count > 0) {
        size_t fcap = (size_t)lowered->functions.count;
        const char **dlls = arena_alloc(fcap * sizeof *dlls);
        size_t dcount = 0u;
        for (int i = 0; i < lowered->functions.count; i++) {
            const InternalFunction *entry = LIST_AT(lowered->functions, InternalFunction, i);
            if (entry->function != NULL && entry->function->extern_dll != NULL) {
                dlls[dcount++] = entry->function->extern_dll;
            }
        }
        if (dcount > 0u) {
            extra = arena_alloc(dcount * sizeof *extra);
            extra_count = bsd_collect_extra_needed(target, dlls, dcount, extra);
        }
    }
    BsdElfInput in = {
        .target = target, .cpu = TARGET_CPU_RISCV64, .shared_name = shared_name,
        .e_flags = e_flags != 0u ? e_flags : 4u,
        .text_bytes = text_copy + entry_elf, .text_size = (size_t)(text_filesz - entry_elf),
        .text_rva = page + entry_elf, .text_seg_size = text_seg_size,
        .data_bytes = data_buf, .data_seg_size = data_seg_size, .data_rva = data_rva,
        .got_rva = got_rva, .got_size = import_count * 8u, .entry_off = page + entry_elf,
        .imports = import_names, .import_count = import_count,
        .extra_needed = extra, .extra_needed_count = extra_count,
        .relocs = relocs, .reloc_count = f, .exports = exports, .export_count = exp_count,
    };
    return bsd_build_elf64(&in);
}

static void free_riscv64_lowered(InternalProgram *lowered) {
    free(lowered->instructions.data); free(lowered->data.data); free(lowered->writable.data);
    free(lowered->globals.items); free(lowered->strings.items); free(lowered->arm64_asm_labels.items);
    free(lowered->arm64_asm_references.items); free(lowered->arm64_pointer_fixups.data);
    free(lowered->darwin_imports.items);
}

TextBuffer emit_bsd_riscv64_program(const Program *program, const char *shared_name, const Program *runtime,
                                    const PointerList *units, const char **listing) {
    (void)listing;
    InternalProgram lowered = {
        .label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize, .darwin = true,
        .cpu = TARGET_CPU_RISCV64, .arm64_sync_output = program->arm64_sync_output,
        .runtime_libraries = runtime, .source_program = program, .arm64_zero_fill = 24,
    };
    Riscv64ExportRec *exps = NULL;
    size_t exp_count = 0;
    if (shared_name != NULL) {
        size_t cap = (size_t)(program->functions.count + program->globals.count);
        exps = cap > 0 ? arena_alloc(cap * sizeof *exps) : NULL;
        for (int i = 0; i < program->functions.count; i++) {
            const Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->is_exported) {
                exps[exp_count++] = (Riscv64ExportRec){.name = fn->name, .label = internal_function_label(&lowered, fn)};
            }
        }
        for (int i = 0; i < program->globals.count; i++) {
            const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, i);
            if (var->is_exported) {
                const InternalGlobal *g = internal_arm64_global_slot(&lowered, var->symbol);
                if (g != NULL) {
                    exps[exp_count++] = (Riscv64ExportRec){.name = var->name, .is_global = true, .zero_fill = g->zero_fill, .offset = g->offset};
                }
            }
        }
    } else {
        const Function *main_fn = find_function(program, "main");
        lowered.arguments = main_fn->parameters.count != 0;
        bsd_riscv64_entry(&lowered, internal_function_label(&lowered, main_fn), main_fn->return_type == TYPE_VOID);
    }
    if (!internal_lower_functions(&lowered, shared_name == NULL)) {
        fatal_error("Rasm's BSD RISC-V64 backend cannot lower this program");
    }
    bsd_riscv64_runtime(&lowered);
    internal_riscv64_link_asm(&lowered, units, NULL, NULL);
    bsd_riscv64_emit_stubs(&lowered);
    internal_peephole_optimize(&lowered);
    size_t count = lowered.instructions.length / sizeof(EncoderInstruction);
    size_t wide_literals = 0, thread_primitives = 0;
    const EncoderInstruction *insns = (const EncoderInstruction *)lowered.instructions.data;
    for (size_t i = 0; i < count; i++) {
        wide_literals += insns[i].operation == ENCODER_MOV_LITERAL;
        thread_primitives += insns[i].operation == ENCODER_RISCV64_THREAD_PRIMITIVE;
    }
    size_t cap = 4096u + count * 16u + 16u * wide_literals + 80u * thread_primitives +
                 lowered.data.length + lowered.writable.length + 1024u;
    size_t word_cap = 4u * count + 4u * wide_literals + 20u * thread_primitives;
    Riscv64Instruction *words = arena_alloc((word_cap == 0u ? 1u : word_cap) * sizeof *words);
    uint8_t *widths = arena_alloc(count == 0u ? 1u : count);
    uint8_t *elf = arena_alloc(cap);
    int32_t *positions = arena_alloc((size_t)lowered.label_count * sizeof *positions);
    int size = rzc_encode_linux_riscv64(
        elf, (int64_t)cap, (EncoderInstruction *)lowered.instructions.data, (int64_t)count,
        (uint8_t *)lowered.data.data, (int64_t)lowered.data.length, positions, lowered.label_count,
        words, (int64_t)word_cap, widths, (int64_t)count,
        (uint8_t *)lowered.writable.data, (int64_t)lowered.writable.length, (int32_t)lowered.arm64_zero_fill,
        (uint64_t *)lowered.arm64_pointer_fixups.data,
        (int64_t)(lowered.arm64_pointer_fixups.length / sizeof(uint64_t)));
    TextBuffer out = size > 0 ? build_bsd_riscv64_elf(&lowered, program->target, shared_name, elf, (size_t)size, positions, exps, exp_count) : (TextBuffer){0};
    free_riscv64_lowered(&lowered);
    return out;
}
#endif
