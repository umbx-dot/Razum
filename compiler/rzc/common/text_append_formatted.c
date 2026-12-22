#include "common/text_buffer.h"

#include <stdio.h>
#include <stdlib.h>

#include "common/diagnostics.h"

void text_append_formatted(TextBuffer *buffer, const char *format, va_list arguments) {
    char local[256];
    va_list measuring;
    va_copy(measuring, arguments);
    int length = vsnprintf(local, sizeof local, format, measuring);
    va_end(measuring);
    if (length < 0) {
        fatal_error("invalid output format");
    }
    if ((size_t)length < sizeof local) {
        text_append_bytes(buffer, local, (size_t)length);
        return;
    }
    char *formatted = malloc((size_t)length + 1);
    if (formatted == NULL) {
        fatal_error("out of memory");
    }
    vsnprintf(formatted, (size_t)length + 1, format, arguments);
    text_append_bytes(buffer, formatted, (size_t)length);
    free(formatted);
}
