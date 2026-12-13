#include "syntax/syntax.h"

#include <string.h>

const char *arm64_text_replacement(const Function *function) {
    static const char TEXT[] = "<rzc>/libraries/text/";
    if (!function->is_library || strncmp(function->source_path, TEXT, sizeof TEXT - 1) != 0) {
        return NULL;
    }
    static const struct {
        const char *name;
        const char *replacement;
    } REPLACEMENTS[] = {
        {"compare", "arm64_text_compare"},
        {"concat", "arm64_text_concat"},
        {"copy", "arm64_text_copy"},
        {"double_to_text", "arm64_text_from_double"},
        {"find_char", "arm64_text_find_char"},
        {"int_to_text", "arm64_text_from_int"},
        {"length", "arm64_text_length"},
        {"parse_double", "arm64_parse_real"},
        {"parse_int", "arm64_text_parse_int"},
        {"ulong_to_text", "arm64_text_from_ulong"},
    };
    for (size_t index = 0; index < sizeof REPLACEMENTS / sizeof REPLACEMENTS[0]; index++) {
        if (strcmp(function->name, REPLACEMENTS[index].name) == 0) {
            return REPLACEMENTS[index].replacement;
        }
    }
    return NULL;
}
