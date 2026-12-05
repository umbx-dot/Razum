#pragma once

#include <stddef.h>
#include <stdint.h>

static inline uint64_t input_hash(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t index = 0; index < size; index++) {
        hash = (hash ^ bytes[index]) * UINT64_C(1099511628211);
    }
    return hash;
}

#define INPUT_HASH_SEED UINT64_C(14695981039346656037)
