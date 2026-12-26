#include "common/files.h"
#include "platform/filesystem.h"
#include "platform/process.h"

#include <string.h>

PathKind path_kind(const char *path) {
    (void)path;
    return PATH_MISSING;
}

const char *absolute_input_path(const char *path) {
    return path;
}

bool same_file(const char *left, const char *right) {
    return left != NULL && right != NULL && strcmp(left, right) == 0;
}

void list_files(const char *directory, const char *extension, bool recursive, PointerList *paths) {
    (void)directory;
    (void)extension;
    (void)recursive;
    (void)paths;
}

bool make_executable(const char *path) {
    (void)path;
    return true;
}

char *read_file(const char *path, size_t *length) {
    (void)path;
    if (length != NULL) {
        *length = 0;
    }
    return NULL;
}

bool write_file(const char *path, const char *data, size_t length) {
    (void)path;
    (void)data;
    (void)length;
    return false;
}

bool stderr_is_tty(void) {
    return false;
}

long process_id(void) {
    return 1;
}

int process_worker_count(void) {
    return 1;
}
