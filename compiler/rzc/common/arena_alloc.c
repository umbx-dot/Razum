#include "common/arena.h"

#include <stdlib.h>
#include <stdint.h>

#include "common/diagnostics.h"

enum { ARENA_CHUNK_SIZE = 256 * 1024, ARENA_ALIGNMENT = 16 };

struct ArenaBlock {
    ArenaBlock *previous;
    unsigned char *data;
    size_t used;
    size_t capacity;
};

static Arena default_arena;
static Arena *active_arena = &default_arena;

Arena *arena_select(Arena *arena) {
    Arena *previous = active_arena;
    active_arena = arena;
    return previous;
}

static void clear_blocks(ArenaBlock **head) {
    while (*head != NULL) {
        ArenaBlock *block = *head;
        *head = block->previous;
        free(block->data);
        free(block);
    }
}

void arena_clear(Arena *arena) {
    clear_blocks(&arena->block);
    clear_blocks(&arena->raw_block);
}

void *arena_alloc(size_t size) {
    if (size > SIZE_MAX - (ARENA_ALIGNMENT - 1)) {
        fatal_error("allocation is too large");
    }
    size_t aligned = (size + ARENA_ALIGNMENT - 1) & ~(size_t)(ARENA_ALIGNMENT - 1);
    ArenaBlock *block = active_arena->block;
    if (block == NULL || aligned > block->capacity - block->used) {
        size_t capacity = aligned > ARENA_CHUNK_SIZE ? aligned : ARENA_CHUNK_SIZE;
        ArenaBlock *next = malloc(sizeof *next);
        if (next == NULL) {
            fatal_error("out of memory");
        }
        *next = (ArenaBlock){.previous = block, .data = calloc(1, capacity), .capacity = capacity};
        if (next->data == NULL) {
            fatal_error("out of memory");
        }
        active_arena->block = next;
        block = next;
    }
    void *result = block->data + block->used;
    block->used += aligned;
    return result;
}

void *arena_alloc_raw(size_t size) {
    ArenaBlock *block = active_arena->raw_block;
    if (block == NULL || size > block->capacity - block->used) {
        size_t capacity = size > ARENA_CHUNK_SIZE ? size : ARENA_CHUNK_SIZE;
        ArenaBlock *next = malloc(sizeof *next);
        if (next == NULL) {
            fatal_error("out of memory");
        }
        *next = (ArenaBlock){.previous = block, .data = malloc(capacity), .capacity = capacity};
        if (next->data == NULL) {
            fatal_error("out of memory");
        }
        active_arena->raw_block = next;
        block = next;
    }
    void *result = block->data + block->used;
    block->used += size;
    return result;
}
