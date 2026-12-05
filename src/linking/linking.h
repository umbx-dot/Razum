#pragma once

#include <stdbool.h>

#include "common/list.h"

typedef struct AsmUnit {
    const char *origin;
    const char *text;
    const struct AsmUnit *original;
} AsmUnit;

typedef const AsmUnit *(*AsmUnitResolver)(const AsmUnit *unit, void *context);

typedef struct {
    PointerList units;
    PointerList imports;
} LinkResult;

LinkResult link_units(const char *program_text, const PointerList *available_units, bool imports_exit,
                      AsmUnitResolver resolve, void *context);
void collect_references(const char *text, const char *prefix, PointerList *names);
bool unit_defines(const AsmUnit *unit, const char *label);
