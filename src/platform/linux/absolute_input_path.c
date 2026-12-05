#include "platform/filesystem.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "common/arena.h"

const char *absolute_input_path(const char *path) {
    if (*path == '/') {
        return path;
    }
    char *directory = getcwd(NULL, 0);
    if (directory == NULL) {
        return NULL;
    }
    size_t base = strlen(directory);
    size_t name = strlen(path);
    char *result = arena_alloc(base + name + 2);
    memcpy(result, directory, base);
    result[base] = '/';
    memcpy(result + base + 1, path, name + 1);
    free(directory);
    return result;
}
