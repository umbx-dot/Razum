#include "common/list.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"

static int next_capacity(int current) {
    if (current > INT_MAX / 2 || (size_t)current > SIZE_MAX / sizeof(void *) / 2) {
        fatal_error("too many list entries");
    }
    return current == 0 ? 8 : current * 2;
}

void arena_list_push(PointerList *list, void *item) {
    if (list->count == list->capacity) {
        int capacity = next_capacity(list->capacity);
        void **items = arena_alloc((size_t)capacity * sizeof *items);
        if (list->count != 0) {
            memcpy(items, list->items, (size_t)list->count * sizeof *items);
        }
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = item;
}

void list_push(PointerList *list, void *item) {
    if (list->count == list->capacity) {
        int capacity = next_capacity(list->capacity);
        void **items = realloc(list->items, (size_t)capacity * sizeof *items);
        if (items == NULL) {
            fatal_error("out of memory");
        }
        list->items = items;
        list->capacity = capacity;
    }
    list->items[list->count++] = item;
}
