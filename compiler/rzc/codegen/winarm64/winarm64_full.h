#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "codegen/internal/internal.h"
#endif

typedef struct {
    const char *dll;
    const char *symbol;
    int label;
} WinArm64Import;

typedef struct {
    const char *name;
    uint32_t rva;
} WinArm64Export;

typedef struct {
    const char *dll_name;
    bool gui;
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
    const WinArm64Import *imports;
    size_t import_count;
    const uint32_t *stub_rvas;
    const uint32_t *reloc_rvas;
    size_t reloc_count;
    const WinArm64Export *exports;
    size_t export_count;
} WinArm64PeInput;

const char *winarm64_normalize_dll(const char *dll);
void winarm64_build_idata(TextBuffer *sec, uint32_t sec_rva, const WinArm64Import *imports,
                          size_t import_count, uint64_t *iat_slot_rvas, uint32_t *idt_size,
                          uint32_t *iat_rva, uint32_t *iat_size);
void winarm64_build_edata(TextBuffer *sec, uint32_t sec_rva, const char *dll_name,
                          const WinArm64Export *exports, size_t export_count,
                          uint32_t *exp_rva, uint32_t *exp_size);
void winarm64_build_reloc(TextBuffer *sec, const uint32_t *reloc_rvas, size_t reloc_count);
TextBuffer winarm64_build_pe(const WinArm64PeInput *in);

#ifdef RAZUM_INTERNAL_ENCODER
int winarm64_import_label(InternalProgram *program, const char *dll, const char *symbol);
void winarm64_emit_stubs(InternalProgram *program);
void winarm64_emit_dllmain(InternalProgram *program);
void winarm64_emit_alloc(InternalProgram *program);
void winarm64_emit_release(InternalProgram *program);
void winarm64_entry(InternalProgram *program, int main_label, bool void_main, bool takes_args);
void winarm64_runtime(InternalProgram *program);
bool winarm64_input_leaf(InternalProgram *program, const InternalFunction *entry);
bool winarm64_special_leaf(InternalProgram *program, const InternalFunction *entry);
bool winarm64_leaf(InternalProgram *program, const InternalFunction *entry);
#endif

TextBuffer emit_winarm64_full_program(const Program *program, const char *dll_name,
                                      const Program *runtime, const PointerList *units,
                                      const char **listing);
