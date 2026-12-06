#include "dump_syntax.h"

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "lexing/lexing.h"

static void dump_file(void *path) {
    size_t length;
    const char *source = read_file(path, &length);
    if (source == NULL) {
        fatal_error("could not read parser fixture");
    }
    Program program = {0};
    TokenArray tokens = tokenize_reference(source, length);
    parse_file(tokens, &program, path, source, false);
    dump_program(&program);
}

int main(int argc, char **argv) {
    int status = 0;
    for (int i = 1; i < argc; i++) {
        Arena arena = {0};
        Arena *previous = arena_select(&arena);
        diagnostic_source_path = argv[i];
        diagnostic_count = 0;
        printf("file %s\n", argv[i]);
        if (!diagnostic_try(dump_file, argv[i]) || diagnostic_count != 0) {
            status = 1;
        }
        arena_select(previous);
        arena_clear(&arena);
    }
    return status;
}
