#include "driver/doc_data.h"
#include "driver/driver.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "platform/process.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

int print_doc_command(int argc, char **argv) {
#ifdef RAZUM_NATIVE_FRONTEND
    int32_t show_all = 0;
    int32_t help_flag = 0;
    const char *words[16];
    int32_t word_count = 0;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "-help") == 0 || strcmp(argv[i], "--help") == 0) {
            help_flag = 1;
        } else if (strcmp(argv[i], "-all") == 0 || strcmp(argv[i], "--all") == 0 || strcmp(argv[i], "-a") == 0) {
            show_all = 1;
        } else if (word_count < 16) {
            words[word_count++] = argv[i];
        }
    }
    int32_t color = stderr_is_tty() ? 1 : 0;
    size_t cap = 16384;
    char *buf = malloc(cap);
    if (buf == NULL) {
        return 1;
    }
    int64_t written = rzc_doc_query((NativeDocPackage *)DOC_PACKAGES, DOC_PACKAGE_COUNT,
                                    (NativeDocSymbol *)DOC_SYMBOLS, DOC_SYMBOL_COUNT,
                                    (NativeDocRecipe *)DOC_RECIPES, DOC_RECIPE_COUNT,
                                    (const char **)words, word_count, show_all, help_flag, color,
                                    (uint8_t *)buf, (int64_t)cap);
    if (written >= (int64_t)cap) {
        cap = (size_t)written + 1;
        char *grown = realloc(buf, cap);
        if (grown == NULL) {
            free(buf);
            return 1;
        }
        buf = grown;
        written = rzc_doc_query((NativeDocPackage *)DOC_PACKAGES, DOC_PACKAGE_COUNT,
                                (NativeDocSymbol *)DOC_SYMBOLS, DOC_SYMBOL_COUNT,
                                (NativeDocRecipe *)DOC_RECIPES, DOC_RECIPE_COUNT,
                                (const char **)words, word_count, show_all, help_flag, color,
                                (uint8_t *)buf, (int64_t)cap);
    }
    if (written < 0) {
        free(buf);
        fprintf(stderr, "rzc doc: no matching package, symbol, or recipe for '%s'\n", word_count > 0 ? words[0] : "");
        fprintf(stderr, "Run 'rzc doc' to list all packages and cookbook recipes.\n");
        return 1;
    }
    fwrite(buf, 1, (size_t)written, stdout);
    free(buf);
    return 0;
#else
    (void)argc;
    (void)argv;
    puts("rzc doc requires the native Razum frontend build");
    return 0;
#endif
}
