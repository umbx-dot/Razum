#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

typedef struct {
    const char *name;
    uint64_t value;
    uint64_t size;
    bool is_function;
} Elf64Export;

typedef struct {
    uint64_t offset;
    uint32_t sym_index;
    uint32_t type;
    int64_t addend;
} Elf64Rela;

TextBuffer emit_loong64_program(const Program *program, bool object, const char *shared_name);
TextBuffer emit_s390x_program(const Program *program, bool object, const char *shared_name);
TextBuffer emit_ppc64_program(const Program *program, bool little_endian, bool object, const char *shared_name);
TextBuffer emit_mips64_program(const Program *program, bool little_endian, bool object, const char *shared_name);
TextBuffer emit_sparc64_program(const Program *program, bool object, const char *shared_name);

TextBuffer emit_elf64_relocatable(uint16_t machine, uint32_t e_flags, bool big_endian,
                                  const char *text, size_t text_len,
                                  const char *data, size_t data_len,
                                  const Elf64Rela *relas, int rela_count,
                                  const Elf64Export *exports, int export_count);

void elf64_shared_layout(size_t text_len, const char *soname,
                         const Elf64Export *exports, int export_count,
                         uint64_t *code_vaddr_out, uint64_t *data_off_out, uint64_t *data_vaddr_out);

TextBuffer emit_elf64_shared(uint16_t machine, uint32_t e_flags, bool big_endian,
                             const char *soname,
                             const char *text, size_t text_len,
                             const char *data, size_t data_len,
                             uint64_t code_vaddr, uint64_t data_off, uint64_t data_vaddr,
                             const Elf64Export *exports, int export_count);
