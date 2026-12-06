#include "driver/driver.h"

#include <string.h>

#include "common/input_hash.h"

void record_input(TextBuffer **inputs, char kind, const char *path, const char *text, size_t size) {
    if (*inputs == NULL) {
        return;
    }
    if (strpbrk(path, "\r\n") != NULL) {
        *inputs = NULL;
        return;
    }
    if (kind == 'F') {
        uint64_t hash = input_hash(INPUT_HASH_SEED, text, size);
        text_line(*inputs, "F%016llx %s", (unsigned long long)hash, path);
    } else {
        text_line(*inputs, "%c%s", kind, path);
    }
}

void record_input_list(TextBuffer **inputs, char kind, const char *path, PathKind status, const PointerList *paths, int first) {
    if (*inputs == NULL) {
        return;
    }
    if (strpbrk(path, "\r\n") != NULL) {
        *inputs = NULL;
        return;
    }
    uint64_t hash = input_list_hash(status, paths, first);
    text_line(*inputs, "%c%016llx %s", kind, (unsigned long long)hash, path);
}
