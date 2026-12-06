#pragma once

#include <stdbool.h>
#include <string.h>

static inline bool version_option(int argc, char **argv) {
    return argc == 2 && (strcmp(argv[1], "-v") == 0 || strcmp(argv[1], "-version") == 0 ||
                         strcmp(argv[1], "--version") == 0);
}
