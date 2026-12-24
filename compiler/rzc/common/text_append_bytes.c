#include "common/text_buffer.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "common/diagnostics.h"

void text_append_bytes(TextBuffer *buffer, const char *bytes, size_t length) {
    if (length >= SIZE_MAX - buffer->length) {
        fatal_error("text buffer is too large");
    }
    size_t required = buffer->length + length + 1;
    if (required > buffer->capacity) {
        size_t capacity = buffer->capacity == 0 ? 4096 : buffer->capacity;
        while (required > capacity) {
            capacity = capacity > SIZE_MAX / 2 ? required : capacity * 2;
        }
        char *data = realloc(buffer->data, capacity);
        if (data == NULL) {
            fatal_error("out of memory");
        }
        buffer->data = data;
        buffer->capacity = capacity;
    }
    if (length != 0) {
        memcpy(buffer->data + buffer->length, bytes, length);
    }
    buffer->length += length;
    buffer->data[buffer->length] = '\0';
}
