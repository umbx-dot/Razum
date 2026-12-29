#include "codegen/darwin/darwin.h"

#ifdef RAZUM_ARM64_ENCODER
#include <stdlib.h>
#include <string.h>

#include "checking/checking.h"
#include "codegen/internal/internal.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint64_t align_up(uint64_t v, uint64_t a) {
    return (v + a - 1u) & ~(a - 1u);
}

static void patch_arm64_got_stub(uint8_t *text_buf, uint64_t stub_rva, uint64_t slot_rva) {
    int64_t page_delta = (int64_t)(slot_rva >> 12) - (int64_t)(stub_rva >> 12);
    uint32_t pd = (uint32_t)page_delta;
    uint32_t adrp = 0x90000010u | ((pd & 3u) << 29) | (((pd >> 2) & 0x7ffffu) << 5);
    uint32_t ldr = 0xf9400210u | (uint32_t)(((slot_rva & 0xfffu) >> 3) << 10);
    wr32(text_buf + 0, adrp);
    wr32(text_buf + 4, ldr);
    wr32(text_buf + 8, 0xd61f0200u);
}

static TextBuffer build_darwin_arm64_macho(const InternalProgram *lowered, const uint8_t *elf, size_t elf_len,
                                           const int32_t *positions) {
    uint64_t phoff = rd64(elf + 32u);
    uint16_t phnum = (uint16_t)(elf[56] | (elf[57] << 8));
    uint64_t elf_base = UINT64_C(0x400000);
    uint64_t entry_elf = rd64(elf + 24u) - elf_base;
    uint64_t text_filesz = 0;
    uint64_t data_off = 0, data_vaddr = 0, data_filesz = 0, data_memsz = 0;
    bool has_data = false;
    for (uint16_t i = 0; i < phnum; i++) {
        const uint8_t *ph = elf + phoff + (size_t)i * 56u;
        uint32_t p_type = rd32(ph + 0);
        uint32_t p_flags = rd32(ph + 4);
        if (p_type != 1u) {
            continue;
        }
        if ((p_flags & 1u) != 0) {
            text_filesz = rd64(ph + 32u);
        } else {
            has_data = true;
            data_off = rd64(ph + 8u);
            data_vaddr = rd64(ph + 16u) - elf_base;
            data_filesz = rd64(ph + 32u);
            data_memsz = rd64(ph + 40u);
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
    uint64_t rw_cursor = pad + data_memsz;
    uint64_t got_rel = align_up(rw_cursor, 8u);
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
        uint64_t elf_stub_off = (uint64_t)(positions[imp->label] - 1);
        uint64_t stub_rva = shift + elf_stub_off;
        uint64_t slot_rva = got_rva + i * 8u;
        patch_arm64_got_stub(text_copy + elf_stub_off, stub_rva, slot_rva);
        fixups[f++] = (MachOFixup){.rva = slot_rva, .value = i, .is_bind = true};
    }
    MachOInput in = {
        .arm64 = true,
        .text_bytes = text_copy + entry_elf,
        .text_size = (size_t)(text_filesz - entry_elf),
        .text_rva = shift + entry_elf,
        .text_seg_size = text_seg_size,
        .data_bytes = data_buf,
        .data_seg_size = data_seg_size,
        .data_rva = data_rva,
        .data_sec_rva = has_data ? shift + data_vaddr : 0,
        .data_sec_size = has_data ? data_memsz : 0,
        .got_rva = got_rva,
        .got_size = import_count * 8u,
        .entry_off = shift + entry_elf,
        .imports = import_names,
        .import_count = import_count,
        .fixups = fixups,
        .fixup_count = f,
    };
    return darwin_build_macho(&in);
}

TextBuffer emit_darwin_arm64_program(const Program *program, const Program *runtime, const PointerList *units,
                                     const char **listing) {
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
    const Function *main_fn = find_function(program, "main");
    lowered.arguments = main_fn->parameters.count != 0;
    int main_label = internal_function_label(&lowered, main_fn);
    darwin_arm64_entry(&lowered, main_label, main_fn->return_type == TYPE_VOID);
    if (!internal_lower_functions(&lowered, true)) {
        fatal_error("Rasm's macOS ARM64 backend cannot lower this program");
    }
    darwin_arm64_runtime(&lowered);
    internal_arm64_link_asm(&lowered, units, NULL, NULL);
    darwin_arm64_emit_stubs(&lowered);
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
    TextBuffer out = size > 0 ? build_darwin_arm64_macho(&lowered, elf, (size_t)size, positions) : (TextBuffer){0};
    free(lowered.instructions.data);
    free(lowered.data.data);
    free(lowered.writable.data);
    free(lowered.globals.items);
    free(lowered.strings.items);
    free(lowered.arm64_asm_labels.items);
    free(lowered.arm64_asm_references.items);
    free(lowered.arm64_pointer_fixups.data);
    free(lowered.darwin_imports.items);
    return out;
}
#endif
