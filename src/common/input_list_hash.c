#include "common/input_list_hash.h"

#include <string.h>

#include "common/input_hash.h"

uint64_t input_list_hash(PathKind kind, const PointerList *paths, int first) {
    unsigned char category = (unsigned char)kind;
    uint64_t hash = input_hash(INPUT_HASH_SEED, &category, 1);
    for (int index = first; index < paths->count; index++) {
        const char *path = LIST_AT(*paths, const char, index);
        hash = input_hash(hash, path, strlen(path) + 1);
    }
    return hash;
}
