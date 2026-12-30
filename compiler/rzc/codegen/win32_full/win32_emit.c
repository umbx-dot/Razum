#include "codegen/win32_full/win32_full.h"
#include "codegen/internal/internal_peephole.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static uint32_t align_up32(uint32_t v, uint32_t a) { return (v + a - 1u) & ~(a - 1u); }

typedef struct {
    const char *name;
    int label;
    bool is_global;
    bool zero_fill;
    uint32_t offset;
} Win32ExportRec;

static void add_patch(Win32Patch *patches, size_t *count, uint32_t off, const uint8_t *bytes, uint8_t len) {
    Win32Patch *p = &patches[(*count)++]; p->offset = off; p->length = len; memcpy(p->bytes, bytes, len);
}

static TextBuffer build_pe_from_elf32(const InternalProgram *lowered, const Program *program,
                                      const char *dll_name, const uint8_t *elf, size_t elf_len,
                                      const int32_t *positions, int entry_label,
                                      const Win32RuntimeLabels *rt,
                                      const Win32ExportRec *exps, size_t exp_count) {
    const uint32_t dyn_size = 96u;
    uint32_t phoff = rd32(elf + 28u);
    uint16_t phnum = (uint16_t)(elf[44] | (elf[45] << 8));
    uint32_t text_filesz = 0, data_off = 0, data_vaddr = 0, data_filesz = 0, data_memsz = 0;
    bool has_data = false;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 32u;
        if (rd32(ph) != 1u) { continue; }
        if ((rd32(ph + 24u) & 1u) != 0) {
            text_filesz = rd32(ph + 16u);
        } else if (rd32(ph + 16u) >= dyn_size) {
            has_data = true;
            data_off = rd32(ph + 4u) + dyn_size; data_vaddr = rd32(ph + 8u) + dyn_size;
            data_filesz = rd32(ph + 16u) - dyn_size; data_memsz = rd32(ph + 20u) - dyn_size;
        }
    }
    const uint32_t shift = 0x1000u;
    if (text_filesz > elf_len) { text_filesz = (uint32_t)elf_len; }
    uint32_t image_base = dll_name != NULL ? 0x10000000u : 0x00400000u;
    uint32_t data_rva = has_data ? ((shift + data_vaddr) & ~0xFFFu) : align_up32(shift + text_filesz, 0x1000u);
    uint32_t data_pad = has_data ? (shift + data_vaddr) - data_rva : 0u;
    uint8_t *data_buf = (has_data && data_filesz > 0) ? arena_alloc(data_filesz) : NULL;
    if (data_buf != NULL) { memcpy(data_buf, elf + data_off, data_filesz); }
    size_t rebase_count = lowered->arm64_pointer_fixups.length / sizeof(uint64_t);
    uint32_t *reloc_rvas = rebase_count > 0 ? arena_alloc(rebase_count * sizeof *reloc_rvas) : NULL;
    const uint64_t *raw_fixups = (const uint64_t *)lowered->arm64_pointer_fixups.data;
    for (size_t i = 0; i < rebase_count && data_buf != NULL; i++) {
        uint32_t site = (uint32_t)raw_fixups[i];
        uint32_t val = rd32(data_buf + site);
        wr32(data_buf + site, image_base + shift + val);
        reloc_rvas[i] = data_rva + data_pad + site;
    }
    size_t import_count = (size_t)lowered->darwin_imports.count;
    Win32Import *imports = import_count > 0 ? arena_alloc(import_count * sizeof *imports) : NULL;
    uint32_t *stub_rvas = import_count > 0 ? arena_alloc(import_count * sizeof *stub_rvas) : NULL;
    for (size_t i = 0; i < import_count; i++) {
        const Win32Import *imp = LIST_AT(lowered->darwin_imports, Win32Import, (int)i);
        imports[i] = *imp;
        stub_rvas[i] = (uint32_t)positions[imp->label];
    }
    Win32Export *exports = exp_count > 0 ? arena_alloc(exp_count * sizeof *exports) : NULL;
    uint32_t zero_rva = data_vaddr + align_up32(data_filesz, 16u);
    for (size_t i = 0; i < exp_count; i++) {
        uint32_t rva = exps[i].is_global
            ? shift + (exps[i].zero_fill ? zero_rva : data_vaddr) + exps[i].offset
            : shift + (uint32_t)positions[exps[i].label];
        exports[i] = (Win32Export){.name = exps[i].name, .rva = rva};
    }
    Win32Patch patches[3];
    size_t patch_count = 0;
    if (rt->dllmain_fn > 0) {
        static const uint8_t ret12[3] = {0xC2u, 0x0Cu, 0x00u};
        add_patch(patches, &patch_count, (uint32_t)positions[rt->dllmain_fn] + 5u, ret12, 3);
    }
    if (rt->try_lock > 0) {
        static const uint8_t code[9] = {0xF0u, 0x87u, 0x08u, 0x89u, 0xC8u, 0x83u, 0xF0u, 0x01u, 0xC3u};
        add_patch(patches, &patch_count, (uint32_t)positions[rt->try_lock], code, 9);
    }
    if (rt->unlock > 0) {
        static const uint8_t code[5] = {0x31u, 0xC9u, 0x87u, 0x08u, 0xC3u};
        add_patch(patches, &patch_count, (uint32_t)positions[rt->unlock], code, 5);
    }
    Win32PeInput in = {
        .dll_name = dll_name, .gui = program->is_window_program, .image_base = image_base,
        .text_bytes = elf, .text_size = text_filesz, .text_rva = shift,
        .entry_rva = shift + (uint32_t)positions[entry_label],
        .data_bytes = data_buf, .data_filesz = data_filesz, .data_memsz = data_memsz,
        .data_rva = data_rva, .data_pad = data_pad,
        .imports = imports, .import_count = import_count, .stub_rvas = stub_rvas,
        .reloc_rvas = reloc_rvas, .reloc_count = rebase_count,
        .exports = exports, .export_count = exp_count,
        .patches = patches, .patch_count = patch_count,
    };
    return win32_build_pe(&in);
}

static void free_lowered(InternalProgram *lowered) {
    free(lowered->instructions.data); free(lowered->data.data);
    free(lowered->writable.data); free(lowered->globals.items);
    free(lowered->strings.items); free(lowered->arm64_pointer_fixups.data);
    free(lowered->darwin_imports.items);
}

TextBuffer emit_win32_full_program(const Program *program, const char *dll_name,
                                   const Program *runtime, const PointerList *units,
                                   const char **listing) {
    (void)units; (void)listing;
    InternalProgram lowered = {
        .label_count = ENCODER_FUNCTION_LABEL, .optimize = program->optimize,
        .windows = true, .darwin = false, .cpu = TARGET_CPU_I386,
        .window_program = program->is_window_program,
        .runtime_libraries = runtime, .source_program = program,
    };
    Win32RuntimeLabels rt = {0};
    Win32ExportRec *exps = NULL;
    size_t exp_count = 0;
    int entry_label = internal_label(&lowered);
    if (dll_name != NULL) {
        rt.dllmain_fn = entry_label;
        win32_emit_dllmain(&lowered, entry_label);
        size_t cap = (size_t)(program->functions.count + program->globals.count);
        exps = cap > 0 ? arena_alloc(cap * sizeof *exps) : NULL;
        for (int i = 0; i < program->functions.count; i++) {
            const Function *fn = LIST_AT(program->functions, Function, i);
            if (fn->is_exported) {
                int body = internal_function_label(&lowered, fn);
                int thunk = internal_label(&lowered);
                if (!win32_emit_export_thunk(&lowered, fn, thunk, body)) {
                    free_lowered(&lowered);
                    return (TextBuffer){0};
                }
                exps[exp_count++] = (Win32ExportRec){.name = fn->name, .label = thunk};
            }
        }
        for (int i = 0; i < program->globals.count; i++) {
            const GlobalVariable *var = LIST_AT(program->globals, GlobalVariable, i);
            if (var->is_exported) {
                const InternalGlobal *g = internal_linux32_global_slot(&lowered, var->symbol);
                if (g != NULL) {
                    exps[exp_count++] = (Win32ExportRec){.name = var->name, .is_global = true, .zero_fill = g->zero_fill, .offset = g->offset};
                }
            }
        }
    } else {
        const Function *main_fn = find_function(program, "main");
        lowered.arguments = main_fn->parameters.count != 0;
        int main_label = internal_function_label(&lowered, main_fn);
        win32_entry(&lowered, entry_label, main_label, main_fn->return_type == TYPE_VOID, lowered.arguments);
    }
    if (!internal_lower_functions(&lowered, dll_name == NULL)) {
        fatal_error("Rasm's Windows 32-bit backend cannot lower this program");
    }
    internal_linux32_divmod(&lowered);
    internal_linux32_io(&lowered);
    internal_linux32_wide_runtime(&lowered);
    win32_rewrite_syscalls(&lowered, &rt);
    win32_runtime(&lowered, &rt);
    win32_emit_stubs(&lowered);
    internal_peephole_optimize(&lowered);
    size_t count = lowered.instructions.length / sizeof(EncoderInstruction);
    size_t pointers = lowered.arm64_pointer_fixups.length / sizeof(uint64_t);
    size_t cap = 8192u + count * 64u + pointers * 32u + lowered.extra_code_padding +
                 lowered.data.length + lowered.writable.length + 1024u;
    uint8_t *elf = arena_alloc(cap);
    int32_t *positions = arena_alloc((size_t)lowered.label_count * sizeof *positions);
    static const uint8_t soname[] = "rz.dll";
    EncoderObjectSymbol dummy_sym = {0};
    uint8_t dummy_name = 0;
    int size = rzc_encode_linux32_library(
        elf, (int64_t)cap, (EncoderInstruction *)lowered.instructions.data, (int64_t)count,
        (uint8_t *)lowered.data.data, (int64_t)lowered.data.length, positions, lowered.label_count,
        &dummy_sym, 0, &dummy_name, 0, (uint8_t *)soname, (int64_t)sizeof soname,
        (uint8_t *)lowered.writable.data, (int64_t)lowered.writable.length,
        (int32_t)lowered.arm64_zero_fill, (uint64_t *)lowered.arm64_pointer_fixups.data,
        (int64_t)pointers, 0);
    TextBuffer out = size > 0 ? build_pe_from_elf32(&lowered, program, dll_name, elf, (size_t)size, positions, entry_label, &rt, exps, exp_count) : (TextBuffer){0};
    free_lowered(&lowered);
    return out;
}
#endif
