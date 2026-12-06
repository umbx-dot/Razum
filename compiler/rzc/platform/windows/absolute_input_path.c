#include "platform/filesystem.h"

#include <windows.h>

#include "common/arena.h"

const char *absolute_input_path(const char *path) {
    DWORD capacity = GetFullPathNameA(path, 0, NULL, NULL);
    if (capacity == 0) {
        return NULL;
    }
    char *result = arena_alloc(capacity);
    DWORD length = GetFullPathNameA(path, capacity, result, NULL);
    return length > 0 && length < capacity ? result : NULL;
}
