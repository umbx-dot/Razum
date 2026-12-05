#pragma once

#include <stdint.h>

#include "common/list.h"
#include "platform/filesystem.h"

enum { INPUT_RAZUM_TREE = 'R', INPUT_ASSEMBLY_TREE = 'A', INPUT_MODULE_FOLDER = 'M' };

static inline const char *input_list_extension(char kind) {
    return kind == INPUT_ASSEMBLY_TREE ? ".asm" : ".rz";
}

static inline bool input_list_recursive(char kind) {
    return kind != INPUT_MODULE_FOLDER;
}

uint64_t input_list_hash(PathKind kind, const PointerList *paths, int first);
