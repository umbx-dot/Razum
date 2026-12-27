#pragma once

#include <stdint.h>

typedef struct {
    const char *name;
    const char *summary;
    const char *example;
} DocPackage;

typedef struct {
    const char *pkg;
    const char *name;
    const char *kind;
    const char *sig;
    const char *desc;
    const char *example;
    const char *source;
    const char *unpack;
    int32_t is_primary;
} DocSymbol;

typedef struct {
    const char *id;
    const char *title;
    const char *desc;
    const char *code;
    const char *keywords;
} DocRecipe;

extern const DocPackage DOC_PACKAGES[];
extern const int DOC_PACKAGE_COUNT;
extern const DocSymbol DOC_SYMBOLS[];
extern const int DOC_SYMBOL_COUNT;
extern const DocRecipe DOC_RECIPES[];
extern const int DOC_RECIPE_COUNT;
