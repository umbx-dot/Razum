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
} Win32Import;

typedef struct {
    const char *name;
    uint32_t rva;
} Win32Export;

typedef struct {
    uint32_t offset;
    uint8_t bytes[16];
    uint8_t length;
} Win32Patch;

typedef struct {
    const char *dll_name;
    bool gui;
    uint32_t image_base;
    const uint8_t *text_bytes;
    size_t text_size;
    uint32_t text_rva;
    uint32_t entry_rva;
    const uint8_t *data_bytes;
    size_t data_filesz;
    size_t data_memsz;
    uint32_t data_rva;
    uint32_t data_pad;
    const Win32Import *imports;
    size_t import_count;
    const uint32_t *stub_rvas;
    const uint32_t *reloc_rvas;
    size_t reloc_count;
    const Win32Export *exports;
    size_t export_count;
    const Win32Patch *patches;
    size_t patch_count;
} Win32PeInput;

const char *win32_normalize_dll(const char *dll);
void win32_build_idata(TextBuffer *sec, uint32_t sec_rva, const Win32Import *imports,
                       size_t import_count, uint32_t *iat_slot_rvas, uint32_t *idt_size,
                       uint32_t *iat_rva, uint32_t *iat_size);
void win32_build_edata(TextBuffer *sec, uint32_t sec_rva, const char *dll_name,
                       const Win32Export *exports, size_t export_count,
                       uint32_t *exp_rva, uint32_t *exp_size);
void win32_build_reloc(TextBuffer *sec, const uint32_t *reloc_rvas, size_t reloc_count);
TextBuffer win32_build_pe(const Win32PeInput *in);

#ifdef RAZUM_INTERNAL_ENCODER
typedef struct {
    int write_stdout;
    int write_stderr;
    int read_stdin;
    int mmap_fn;
    int munmap_fn;
    int try_lock;
    int unlock;
    int exit_fn;
    int udiv64_fn;
    int mul64_fn;
    int dllmain_fn;
} Win32RuntimeLabels;

int win32_import_label(InternalProgram *program, const char *dll, const char *symbol);
void win32_emit_stubs(InternalProgram *program);
void win32_emit_dllmain(InternalProgram *program, int label);
void win32_emit_stdcall_arg(InternalProgram *program, uint32_t src_off, uint32_t dst_off);
void win32_emit_stdcall_imm(InternalProgram *program, uint32_t value, uint32_t dst_off);
void win32_emit_stdcall_addr(InternalProgram *program, uint32_t stack_off, uint32_t dst_off);
bool win32_emit_export_thunk(InternalProgram *program, const Function *function,
                             int thunk_label, int body_label);
void win32_rewrite_syscalls(InternalProgram *program, Win32RuntimeLabels *rt);
void win32_emit_udiv64(InternalProgram *program, int label);
void win32_emit_mul64(InternalProgram *program, int label);
void win32_entry(InternalProgram *program, int entry_label, int main_label,
                 bool void_main, bool takes_args);
void win32_runtime(InternalProgram *program, const Win32RuntimeLabels *rt);
bool win32_special_leaf(InternalProgram *program, const InternalFunction *entry);
bool win32_full_leaf(InternalProgram *program, const InternalFunction *entry);
#endif

TextBuffer emit_win32_full_program(const Program *program, const char *dll_name,
                                   const Program *runtime, const PointerList *units,
                                   const char **listing);
