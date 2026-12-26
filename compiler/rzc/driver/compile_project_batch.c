#include "driver/driver.h"

#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "lexing/lexing.h"
#include "project/batch_format.h"

static char *next_field(char **cursor, const char *end) {
    char *start = *cursor;
    char *terminator = memchr(start, 0, (size_t)(end - start));
    if (terminator == NULL) {
        fatal_error("incomplete project compile batch");
    }
    *cursor = terminator + 1;
    return start;
}

int compile_project_batch(const char *path) {
    size_t length = 0;
    char *data = read_file(path, &length);
    if (data == NULL) {
        fatal_error("cannot read project compile batch %s", path);
    }
    char *cursor = data;
    const char *end = data + length;
    Arena job = {0};
    Arena *previous = arena_select(&job);
    int status = 0;
    int count = 0;
    enable_module_token_cache();
    while (status == 0 && cursor < end) {
        const char *argument_count = next_field(&cursor, end);
        char *after = NULL;
        long argc = strtol(argument_count, &after, 10);
        if (++count > RZ_BATCH_LIMIT || *after != '\0' || argc <= 1 || argc > RZ_BATCH_ARGUMENT_LIMIT) {
            fatal_error("invalid project compile batch");
        }
        const char *receipt = next_field(&cursor, end);
        char **argv = arena_alloc((size_t)(argc + 1) * sizeof *argv);
        for (long index = 0; index < argc; index++) {
            argv[index] = next_field(&cursor, end);
        }
        status = compile_command((int)argc, argv, receipt);
        free(import_folders.items);
        import_folders = (PointerList){0};
        diagnostic_source_path = "<input>";
        clear_diagnostic_sources();
        diagnostic_count = 0;
        arena_clear(&job);
    }
    arena_select(previous);
    return status;
}
