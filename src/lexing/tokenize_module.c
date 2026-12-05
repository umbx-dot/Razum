#include "lexing/lexing.h"

#include <string.h>

#include "common/arena.h"
#include "common/input_hash.h"

enum { CACHE_SLOTS = 2048, SOURCE_BUDGET = 512 * 1024 };

typedef struct {
    uint64_t hash;
    const char *source;
    size_t length;
    TokenArray tokens;
} ModuleTokens;

static ModuleTokens cache[CACHE_SLOTS];
static Arena cache_arena;
static size_t cached_bytes;
static size_t cached_modules;
static bool enabled;

void enable_module_token_cache(void) {
    enabled = true;
}

TokenArray tokenize_module(const char *text, size_t length) {
    if (!enabled) {
        return tokenize(text, length);
    }
    uint64_t hash = input_hash(INPUT_HASH_SEED, text, length);
    size_t slot = (size_t)hash % CACHE_SLOTS;
    while (cache[slot].source != NULL) {
        ModuleTokens *entry = &cache[slot];
        if (entry->hash == hash && entry->length == length && memcmp(entry->source, text, length) == 0) {
            return entry->tokens;
        }
        slot = (slot + 1) % CACHE_SLOTS;
    }
    if (cached_modules >= CACHE_SLOTS / 2 || length > SOURCE_BUDGET - cached_bytes) {
        return tokenize(text, length);
    }
    Arena *previous = arena_select(&cache_arena);
    const char *source = arena_copy_text(text, length);
    TokenArray tokens = tokenize(source, length);
    arena_select(previous);
    cache[slot] = (ModuleTokens){hash, source, length, tokens};
    cached_modules++;
    cached_bytes += length;
    return tokens;
}
