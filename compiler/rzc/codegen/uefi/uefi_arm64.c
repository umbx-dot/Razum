#include "codegen/uefi/uefi.h"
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

static TextBuffer build_efi_from_elf(const InternalProgram *lowered, const uint8_t *elf, size_t elf_len) {
    uint64_t phoff = rd64(elf + 32u);
    uint16_t phnum = (uint16_t)(elf[56] | (elf[57] << 8));
    uint64_t elf_base = UINT64_C(0x400000);
    uint64_t entry_elf = rd64(elf + 24u) - elf_base;
    uint64_t text_filesz = 0;
    uint64_t data_off = 0;
    uint64_t data_vaddr = 0;
    uint64_t data_filesz = 0;
    uint64_t data_memsz = 0;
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
    uint64_t image_base = UINT64_C(0x140000000);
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
    UefiPeInput in = {
        .machine = 0xAA64u,
        .image_base = image_base,
        .text_bytes = elf,
        .text_size = (size_t)text_filesz,
        .text_rva = shift,
        .entry_rva = shift + (uint32_t)entry_elf,
        .data_bytes = data_buf,
        .data_filesz = (size_t)data_filesz,
        .data_memsz = (size_t)data_memsz,
        .data_rva = data_rva,
        .data_pad = data_pad,
        .reloc_rvas = reloc_rvas,
        .reloc_count = rebase_count,
    };
    return uefi_build_pe(&in);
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

TextBuffer emit_uefi_arm64_program(const Program *program, const Program *runtime,
                                   const PointerList *units, const char **listing) {
    (void)listing;
    InternalProgram lowered = {
        .label_count = ENCODER_FUNCTION_LABEL,
        .optimize = program->optimize,
        .windows = false,
        .darwin = false,
        .uefi = true,
        .cpu = TARGET_CPU_ARM64,
        .arm64_sync_output = false,
        .runtime_libraries = runtime,
        .source_program = program,
        .arm64_zero_fill = 32,
    };
    const Function *main_fn = find_function(program, "main");
    if (main_fn == NULL) {
        fatal_error("UEFI ARM64 program requires a main function");
    }
    lowered.arguments = main_fn->parameters.count != 0;
    int main_label = internal_function_label(&lowered, main_fn);
    uefi_arm64_entry(&lowered, main_label, main_fn->return_type == TYPE_VOID, lowered.arguments);
    if (!internal_lower_functions(&lowered, true)) {
        free_lowered(&lowered);
        fatal_error("Rasm's UEFI ARM64 backend cannot lower this program");
    }
    uefi_arm64_runtime(&lowered);
    internal_arm64_link_asm(&lowered, units, NULL, NULL);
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
    TextBuffer out = size > 0 ? build_efi_from_elf(&lowered, elf, (size_t)size) : (TextBuffer){0};
    free_lowered(&lowered);
    return out;
}
#endif
