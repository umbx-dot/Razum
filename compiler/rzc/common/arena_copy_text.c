#include "common/arena.h"

#include <string.h>

char *arena_copy_text(const char *text, size_t length) {
    char *copy = arena_alloc_raw(length + 1);
    if (length > 0) {
        memcpy(copy, text, length);
    }
    copy[length] = '\0';
    return copy;
}
