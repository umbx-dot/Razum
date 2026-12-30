#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "codegen/internal/generated_assembly.h"
#endif

typedef struct {
    uint16_t machine;
    uint64_t image_base;
    const uint8_t *text_bytes;
    size_t text_size;
    uint32_t text_rva;
    uint32_t entry_rva;
    const uint8_t *data_bytes;
    size_t data_filesz;
    size_t data_memsz;
    uint32_t data_rva;
    uint32_t data_pad;
    const uint32_t *reloc_rvas;
    size_t reloc_count;
} UefiPeInput;

void uefi_build_reloc(TextBuffer *sec, const uint32_t *reloc_rvas, size_t reloc_count);
TextBuffer uefi_build_pe(const UefiPeInput *in);
TextBuffer uefi_pe64_to_efi(uint16_t machine, const uint8_t *pe, size_t pe_len,
                            const uint32_t *reloc_data_offsets, size_t reloc_count);

#ifdef RAZUM_ARM64_ENCODER
void uefi_arm64_entry(InternalProgram *program, int main_label, bool void_main, bool takes_args);
void uefi_arm64_runtime(InternalProgram *program);
bool uefi_arm64_leaf(InternalProgram *program, const InternalFunction *entry);
bool uefi_darwin_leaf(InternalProgram *program, const InternalFunction *entry);
TextBuffer emit_uefi_arm64_program(const Program *program, const Program *runtime,
                                   const PointerList *units, const char **listing);
#endif

#ifdef RAZUM_INTERNAL_ENCODER
void uefi_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label,
                         bool arguments, bool void_main);
TextBuffer uefi_x64_convert_pe(const GeneratedAssembly *assembly, const TextBuffer *pe);
void uefi_x64_filter_units(PointerList *units);
const char *uefi_x64_core_asm(void);
const char *uefi_x64_data_asm(void);
const char *uefi_x64_uefi_asm(void);
const char *uefi_x64_sys_asm(void);
#endif
