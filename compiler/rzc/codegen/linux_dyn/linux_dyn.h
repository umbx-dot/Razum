#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"

const char *linux_dyn_map_soname(const char *dll);
TextBuffer linux_dyn_build_elf64(const uint8_t *pe, size_t pe_len,
                                 const char *const *dlls, const char *const *syms,
                                 const uint32_t *slots, size_t import_count,
                                 const uint32_t *rebase_data_offsets, size_t rebase_count);
