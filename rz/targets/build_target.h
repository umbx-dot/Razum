#pragma once

#include "project.h"

typedef struct {
    RzTarget *target;
    PointerList files;
    const char *stamp;
    const char *receipt;
} BuildTarget;

void rz_compile_targets(const RzProject *project, const RzOptions *options, const char *stage,
                        const char *compiler, PointerList imports, BuildTarget *targets, int count);
