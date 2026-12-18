#include "codegen/internal/internal.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
#include <limits.h>
#include <string.h>

#include "common/arena.h"

int internal_string_data(InternalProgram *program, const char *text, size_t length) {
    for (int index = 0; index < program->strings.count; index++) {
        const InternalString *entry = LIST_AT(program->strings, InternalString, index);
        if (entry->length == length && (length == 0 || memcmp(program->data.data + entry->offset, text, length) == 0)) {
            return (int)entry->offset;
        }
    }
    if (program->data.length >= INT_MAX || length >= INT_MAX - program->data.length) {
        return -1;
    }
    InternalString *entry = arena_alloc(sizeof *entry);
    *entry = (InternalString){.length = length, .offset = (uint32_t)program->data.length};
    list_push(&program->strings, entry);
    if (length != 0) {
        text_append_bytes(&program->data, text, length);
    }
    text_append_bytes(&program->data, "", 1);
    return (int)entry->offset;
}
#endif
