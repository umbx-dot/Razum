#pragma once

#include <stddef.h>

typedef struct ArenaBlock ArenaBlock;

typedef struct {
    ArenaBlock *block;
    ArenaBlock *raw_block;
} Arena;

Arena *arena_select(Arena *arena);
void arena_clear(Arena *arena);
void *arena_alloc(size_t size);
void *arena_alloc_raw(size_t size);
char *arena_copy_text(const char *text, size_t length);
