#include "codegen/darwin/darwin.h"

#ifdef RAZUM_ARM64_ENCODER
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "codegen/internal/internal.h"
#include "codegen/internal/internal_peephole.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32); }
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v); p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static uint64_t align_up(uint64_t v, uint64_t a) { return (v + a - 1u) & ~(a - 1u); }

static void patch_arm64_got_stub(uint8_t *text_buf, uint64_t stub_rva, uint64_t slot_rva) {
    uint32_t pd = (uint32_t)((int64_t)(slot_rva >> 12) - (int64_t)(stub_rva >> 12));
    wr32(text_buf + 0, 0x90000010u | ((pd & 3u) << 29) | (((pd >> 2) & 0x7ffffu) << 5));
    wr32(text_buf + 4, 0xf9400210u | (uint32_t)(((slot_rva & 0xfffu) >> 3) << 10));
    wr32(text_buf + 8, 0xd61f0200u);
}

static char *c_sym_name(const char *name) {
    size_t n = strlen(name) + 2u;
    char *s = arena_alloc(n);
    snprintf(s, n, "_%s", name);
    return s;
}

typedef struct {
    const char *name;
    int label;
    bool is_global;
    bool zero_fill;
    uint32_t offset;
} Arm64ExportRec;

static TextBuffer build_darwin_arm64_macho(const InternalProgram *lowered, Target target, const char *shared_name,
                                           const uint8_t *elf, size_t elf_len, const int32_t *positions,
                                           const Arm64ExportRec *exps, size_t exp_count) {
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
            data_off = rd64(ph + 8u); data_vaddr = rd64(ph + 16u) - elf_base;
            data_filesz = rd64(ph + 32u); data_memsz = rd64(ph + 40u);
        }
    }
    const uint64_t shift = 0x4000u;
    if (text_filesz > elf_len) {
        text_filesz = elf_len;
    }
    uint8_t *text_copy = arena_alloc((size_t)text_filesz);
    memcpy(text_copy, elf, (size_t)text_filesz);
    uint64_t text_seg_size = has_data ? ((shift + data_vaddr) & ~(uint64_t)0x3fffu)
                                      : align_up(shift + text_filesz, 0x4000u);
    uint64_t data_rva = text_seg_size;
    uint64_t pad = has_data ? (shift + data_vaddr) - data_rva : 0u;
    uint64_t got_rel = align_up(pad + data_memsz, 8u);
    size_t import_count = (size_t)lowered->darwin_imports.count;
    uint64_t got_rva = data_rva + got_rel;
    size_t data_seg_size = (size_t)align_up(got_rel + import_count * 8u, 0x4000u);
    if (data_seg_size == 0) {
        data_seg_size = 0x4000u;
    }
    uint8_t *data_buf = arena_alloc(data_seg_size);
    memset(data_buf, 0, data_seg_size);
    if (has_data && data_filesz > 0) {
        memcpy(data_buf + pad, elf + data_off, (size_t)data_filesz);
    }
    const char **import_names = import_count > 0 ? arena_alloc(import_count * sizeof *import_names) : NULL;
    const char **extra_dylibs = import_count > 0 ? arena_alloc(import_count * sizeof *extra_dylibs) : NULL;
    uint8_t *ordinals = import_count > 0 ? arena_alloc(import_count * sizeof *ordinals) : NULL;
    size_t extra_dylib_count = 0u;
    size_t rebase_count = lowered->arm64_pointer_fixups.length / sizeof(uint64_t);
    size_t total_fixups = import_count + rebase_count;
    MachOFixup *fixups = total_fixups > 0 ? arena_alloc(total_fixups * sizeof *fixups) : NULL;
    size_t f = 0;
    const uint64_t *raw_fixups = (const uint64_t *)lowered->arm64_pointer_fixups.data;
    for (size_t i = 0; i < rebase_count; i++) {
        uint32_t site = (uint32_t)raw_fixups[i];
        uint64_t rva = data_rva + pad + site;
        uint64_t val = rd64(data_buf + pad + site);
        fixups[f++] = (MachOFixup){.rva = rva, .value = shift + (val - elf_base), .is_bind = false};
    }
    for (size_t i = 0; i < import_count; i++) {
        const DarwinArm64Import *imp = LIST_AT(lowered->darwin_imports, DarwinArm64Import, (int)i);
        import_names[i] = imp->symbol;
        const char *path = "/usr/lib/libSystem.B.dylib";
        for (int k = 0; k < lowered->functions.count; k++) {
            const InternalFunction *entry = LIST_AT(lowered->functions, InternalFunction, k);
            const Function *fn = entry->function;
            if (fn != NULL && fn->extern_dll != NULL && strcmp(darwin_c_symbol(fn->name), imp->symbol) == 0) {
                path = darwin_map_dylib(fn->extern_dll);
                break;
            }
        }
        if (strcmp(path, "/usr/lib/libSystem.B.dylib") == 0) {
            ordinals[i] = 1u;
        } else {
            size_t found = extra_dylib_count;
            for (size_t j = 0; j < extra_dylib_count; j++) {
                if (strcmp(extra_dylibs[j], path) == 0) {
                    found = j;
                    break;
                }
            }
            if (found == extra_dylib_count) {
                extra_dylibs[extra_dylib_count++] = path;
            }
            ordinals[i] = (uint8_t)(2u + found);
        }
        uint64_t elf_stub_off = (uint64_t)(positions[imp->label] - 1);
        uint64_t stub_rva = shift + elf_stub_off;
        uint64_t slot_rva = got_rva + i * 8u;
        patch_arm64_got_stub(text_copy + elf_stub_off, stub_rva, slot_rva);
        fixups[f++] = (MachOFixup){.rva = slot_rva, .value = i, .is_bind = true};
    }
    MachOExport *exports = exp_count > 0 ? arena_alloc(exp_count * sizeof *exports) : NULL;
    uint64_t zero_rva = data_vaddr + align_up(data_filesz, 16u);
    for (size_t i = 0; i < exp_count; i++) {
        if (exps[i].is_global) {
            uint64_t rva = shift + (exps[i].zero_fill ? zero_rva : data_vaddr) + exps[i].offset;
            exports[i] = (MachOExport){.name = exps[i].name, .rva = rva, .sect = 2u};
        } else {
            uint64_t rva = shift + (uint64_t)(positions[exps[i].label] - 1);
            exports[i] = (MachOExport){.name = exps[i].name, .rva = rva, .sect = 1u};
        }
    }
    MachOInput in = {
        .target = target, .arm64 = true, .dylib_name = shared_name,
        .text_bytes = text_copy + entry_elf, .text_size = (size_t)(text_filesz - entry_elf),
        .text_rva = shift + entry_elf, .text_seg_size = text_seg_size,
        .data_bytes = data_buf, .data_seg_size = data_seg_size, .data_rva = data_rva,
        .data_sec_rva = has_data ? shift + data_vaddr : 0, .data_sec_size = has_data ? data_memsz : 0,
        .got_rva = got_rva, .got_size = import_count * 8u, .entry_off = shift + entry_elf,
        .imports = import_names, .import_count = import_count,
        .extra_dylibs = extra_dylibs, .extra_dylib_count = extra_dylib_count, .import_ordinals = ordinals,
        .fixups = fixups, .fixup_count = f, .exports = exports, .export_count = exp_count,
    };
    return darwin_build_macho(&in);
}

static void free_arm64_lowered(InternalProgram *lowered) {
    free(lowered->instructions.data); free(lowered->data.data); free(lowered->writable.data);
    free(lowered->globals.items); free(lowered->strings.items); free(lowered->arm64_asm_labels.items);
    free(lowered->arm64_asm_references.items); free(lowered->arm64_pointer_fixups.data);
    free(lowered->darwin_imports.items);
}

TextBuffer emit_darwin_arm64_program(const Program *program, const char *shared_name, const Program *runtime,
                                     const PointerList *units, const char **listing) {
    (void)listing;
    InternalProgram lowered = {
        .label_count = ENCODER_FUNCTION_LABEL,
        .optimize = program->optimize,
        .darwin = true,
        .cpu = TARGET_CPU_ARM64,
        .arm64_sync_output = program->arm64_sync_output,
        .runtime_libraries = runtime,
        .source_program = program,
        .arm64_zero_fill = 24,
    };
    Arm64ExportRec *exps = NULL;
    size_t exp_count = 0;
    if (shared_name != NULL) {
        size_t cap = (size_t)(program->functions.count + program->globals.count);
        exps = cap > 0 ? arena_alloc(cap * sizeof *exps) : NULL;
        for (int i = 0; i < program->functions.count; i++) {
            const Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->is_exported) {
                exps[exp_count++] = (Arm64ExportRec){.name = c_sym_name(fn->name), .label = internal_function_label(&lowered, fn)};
            }
        }
        for (int i = 0; i < program->globals.count; i++) {
            const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, i);
            if (var->is_exported) {
                const InternalGlobal *g = internal_arm64_global_slot(&lowered, var->symbol);
                if (g != NULL) {
                    exps[exp_count++] = (Arm64ExportRec){.name = c_sym_name(var->name), .is_global = true, .zero_fill = g->zero_fill, .offset = g->offset};
                }
            }
        }
    } else {
        const Function *main_fn = find_function(program, "main");
        lowered.arguments = main_fn->parameters.count != 0;
        int main_label = internal_function_label(&lowered, main_fn);
        darwin_arm64_entry(&lowered, main_label, main_fn->return_type == TYPE_VOID);
    }
    if (!internal_lower_functions(&lowered, shared_name == NULL)) {
        fatal_error("Rasm's Apple ARM64 backend cannot lower this program");
    }
    darwin_arm64_runtime(&lowered);
    internal_arm64_link_asm(&lowered, units, NULL, NULL);
    darwin_arm64_emit_stubs(&lowered);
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
    TextBuffer out = size > 0 ? build_darwin_arm64_macho(&lowered, program->target, shared_name, elf, (size_t)size, positions, exps, exp_count) : (TextBuffer){0};
    free_arm64_lowered(&lowered);
    return out;
}
#endif
