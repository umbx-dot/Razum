#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"

void elf64_b1(TextBuffer *b, uint8_t v);
void elf64_u16(TextBuffer *b, bool be, uint16_t v);
void elf64_u32(TextBuffer *b, bool be, uint32_t v);
void elf64_u64(TextBuffer *b, bool be, uint64_t v);
void elf64_pad(TextBuffer *b, size_t align);
uint32_t elf64_sysv_hash(const char *name);
void elf64_emit_shdr(TextBuffer *b, bool be, uint32_t name, uint32_t type, uint64_t flags,
                     uint64_t addr, uint64_t offset, uint64_t size,
                     uint32_t link, uint32_t info, uint64_t align, uint64_t entsize);
void elf64_emit_phdr(TextBuffer *b, bool be, uint32_t type, uint32_t flags,
                     uint64_t offset, uint64_t vaddr, uint64_t filesz, uint64_t memsz, uint64_t align);
void elf64_emit_sym(TextBuffer *b, bool be, uint32_t name, uint8_t info, uint8_t other,
                    uint16_t shndx, uint64_t value, uint64_t size);
