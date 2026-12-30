#include "codegen/winarm64/winarm64_full.h"
#include "codegen/internal/internal_peephole.h"

#ifdef RAZUM_ARM64_ENCODER
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static void wr64(uint8_t *p, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        p[i] = (uint8_t)(v >> (i * 8));
    }
}

static uint32_t align_up32(uint32_t v, uint32_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

typedef struct {
    const char *name;
    int label;
    bool is_global;
    bool zero_fill;
    uint32_t offset;
} WinArm64ExportRec;

static TextBuffer build_pe_from_elf(const InternalProgram *lowered, const Program *program,
                                    const char *dll_name, const uint8_t *elf, size_t elf_len,
                                    const int32_t *positions, const WinArm64ExportRec *exps,
                                    size_t exp_count) {
    uint64_t phoff = rd64(elf + 32u);
    uint16_t phnum = (uint16_t)(elf[56] | (elf[57] << 8));
    uint64_t elf_base = UINT64_C(0x400000);
    uint64_t entry_elf = rd64(elf + 24u) - elf_base;
    uint64_t text_filesz = 0, data_off = 0, data_vaddr = 0, data_filesz = 0, data_memsz = 0;
    bool has_data = false;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 56u;
        if (rd32(ph) != 1u) {
            continue;
        }
        if ((rd32(ph + 4) & 1u) != 0) {
            text_filesz = rd64(ph + 32u);
        } else {
            has_data = true;
            data_off = rd64(ph + 8u);
            data_vaddr = rd64(ph + 16u) - elf_base;
            data_filesz = rd64(ph + 32u);
            data_memsz = rd64(ph + 40u);
        }
    }
    const uint32_t shift = 0x1000u;
    if (text_filesz > elf_len) {
        text_filesz = elf_len;
    }
    uint64_t image_base = dll_name != NULL ? UINT64_C(0x180000000) : UINT64_C(0x140000000);
    uint32_t data_rva = has_data ? (uint32_t)((shift + data_vaddr) & ~(uint64_t)0xFFFu)
                                 : align_up32(shift + (uint32_t)text_filesz, 0x1000u);
    uint32_t data_pad = has_data ? (uint32_t)(shift + data_vaddr) - data_rva : 0u;
    uint8_t *data_buf = (has_data && data_filesz > 0) ? arena_alloc((size_t)data_filesz) : NULL;
    if (data_buf != NULL) {
        memcpy(data_buf, elf + data_off, (size_t)data_filesz);
    }
    size_t rebase_count = lowered->arm64_pointer_fixups.length / sizeof(uint64_t);
    uint32_t *reloc_rvas = rebase_count > 0 ? arena_alloc(rebase_count * sizeof *reloc_rvas) : NULL;
    const uint64_t *raw_fixups = (const uint64_t *)lowered->arm64_pointer_fixups.data;
    for (size_t i = 0; i < rebase_count; i++) {
        if (data_buf == NULL) {
            break;
        }
        uint32_t site = (uint32_t)raw_fixups[i];
        uint64_t val = rd64(data_buf + site);
        wr64(data_buf + site, image_base + shift + (val - elf_base));
        reloc_rvas[i] = data_rva + data_pad + site;
    }
    size_t import_count = (size_t)lowered->darwin_imports.count;
    WinArm64Import *imports = import_count > 0 ? arena_alloc(import_count * sizeof *imports) : NULL;
    uint32_t *stub_rvas = import_count > 0 ? arena_alloc(import_count * sizeof *stub_rvas) : NULL;
    for (size_t i = 0; i < import_count; i++) {
        const WinArm64Import *imp = LIST_AT(lowered->darwin_imports, WinArm64Import, (int)i);
        imports[i] = *imp;
        stub_rvas[i] = (uint32_t)(positions[imp->label] - 1);
    }
    WinArm64Export *exports = exp_count > 0 ? arena_alloc(exp_count * sizeof *exports) : NULL;
    uint32_t zero_rva = (uint32_t)data_vaddr + align_up32((uint32_t)data_filesz, 16u);
    for (size_t i = 0; i < exp_count; i++) {
        uint32_t rva = exps[i].is_global
            ? shift + (exps[i].zero_fill ? zero_rva : (uint32_t)data_vaddr) + exps[i].offset
            : shift + (uint32_t)(positions[exps[i].label] - 1);
        exports[i] = (WinArm64Export){.name = exps[i].name, .rva = rva};
    }
    WinArm64PeInput in = {
        .dll_name = dll_name, .gui = program->is_window_program, .image_base = image_base,
        .text_bytes = elf, .text_size = (size_t)text_filesz, .text_rva = shift,
        .entry_rva = shift + (uint32_t)entry_elf,
        .data_bytes = data_buf, .data_filesz = (size_t)data_filesz, .data_memsz = (size_t)data_memsz,
        .data_rva = data_rva, .data_pad = data_pad,
        .imports = imports, .import_count = import_count, .stub_rvas = stub_rvas,
        .reloc_rvas = reloc_rvas, .reloc_count = rebase_count,
        .exports = exports, .export_count = exp_count,
    };
    return winarm64_build_pe(&in);
}

static void free_lowered(InternalProgram *lowered) {
    free(lowered->instructions.data);
    free(lowered->data.data);
    free(lowered->writable.data);
    free(lowered->globals.items);
    free(lowered->strings.items);
    free(lowered->arm64_asm_labels.items);
    free(lowered->arm64_asm_references.items);
    free(lowered->arm64_pointer_fixups.data);
    free(lowered->darwin_imports.items);
}

TextBuffer emit_winarm64_full_program(const Program *program, const char *dll_name,
                                      const Program *runtime, const PointerList *units,
                                      const char **listing) {
    (void)listing;
    InternalProgram lowered = {
        .label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
        .windows = true, .darwin = false, .cpu = TARGET_CPU_ARM64,
        .window_program = program->is_window_program,
        .arm64_sync_output = program->arm64_sync_output,
        .runtime_libraries = runtime, .source_program = program,
        .arm64_zero_fill = 24,
    };
    WinArm64ExportRec *exps = NULL;
    size_t exp_count = 0;
    if (dll_name != NULL) {
        winarm64_emit_dllmain(&lowered);
        size_t cap = (size_t)(program->functions.count + program->globals.count);
        exps = cap > 0 ? arena_alloc(cap * sizeof *exps) : NULL;
        for (int i = 0; i < program->functions.count; i++) {
            const Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->is_exported) {
                exps[exp_count++] = (WinArm64ExportRec){.name = fn->name, .label = internal_function_label(&lowered, fn)};
            }
        }
        for (int i = 0; i < program->globals.count; i++) {
            const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, i);
            if (var->is_exported) {
                const InternalGlobal *g = internal_arm64_global_slot(&lowered, var->symbol);
                if (g != NULL) {
                    exps[exp_count++] = (WinArm64ExportRec){.name = var->name, .is_global = true, .zero_fill = g->zero_fill, .offset = g->offset};
                }
            }
        }
    } else {
        const Function *main_fn = find_function(program, "main");
        lowered.arguments = main_fn->parameters.count != 0;
        int main_label = internal_function_label(&lowered, main_fn);
        winarm64_entry(&lowered, main_label, main_fn->return_type == TYPE_VOID, lowered.arguments);
    }
    if (!internal_lower_functions(&lowered, dll_name == NULL)) {
        fatal_error("Rasm's Windows ARM64 backend cannot lower this program");
    }
    winarm64_runtime(&lowered);
    internal_arm64_link_asm(&lowered, units, NULL, NULL);
    winarm64_emit_stubs(&lowered);
    internal_peephole_optimize(&lowered);
    size_t count = lowered.instructions.length / sizeof(EncoderInstruction);
    size_t cap = 4096u + count * 16u + lowered.data.length + lowered.writable.length + 1024u;
    uint8_t *elf = arena_alloc(cap);
    int32_t *positions = arena_alloc((size_t)lowered.label_count * sizeof *positions);
    int size = rzc_encode_linux_arm64(
        elf, (int64_t)cap, (EncoderInstruction *)lowered.instructions.data, (int64_t)count,
        (uint8_t *)lowered.data.data, (int64_t)lowered.data.length, positions, lowered.label_count,
        (uint8_t *)lowered.writable.data, (int64_t)lowered.writable.length, (int32_t)lowered.arm64_zero_fill,
        (uint64_t *)lowered.arm64_pointer_fixups.data,
        (int64_t)(lowered.arm64_pointer_fixups.length / sizeof(uint64_t)));
    TextBuffer out = size > 0 ? build_pe_from_elf(&lowered, program, dll_name, elf, (size_t)size, positions, exps, exp_count) : (TextBuffer){0};
    free_lowered(&lowered);
    return out;
}
#endif
