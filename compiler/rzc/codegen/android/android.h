#pragma once

#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"

TextBuffer android_elf64_to_pie(const uint8_t *elf, size_t len, const uint32_t *data_offsets,
                                size_t reloc_count, const char *interp, const char *needed);
TextBuffer android_elf32_to_pie(const uint8_t *elf, size_t len, uint32_t entry_rva,
                                const char *interp, const char *needed);
