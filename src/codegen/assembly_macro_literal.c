#include "codegen/assembly_macros.h"


static char quote_for_bytes(const char *bytes, size_t length) {
    bool single = false;
    bool double_quote = false;
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        if (byte < 0x20 || byte >= 0x7f) {
            return '`';
        }
        single |= byte == '\'';
        double_quote |= byte == '"';
    }
    return !single ? '\'' : !double_quote ? '"' : '`';
}

static char escape_name(unsigned char byte) {
    switch (byte) {
        case '\a': return 'a';
        case '\b': return 'b';
        case '\t': return 't';
        case '\n': return 'n';
        case '\v': return 'v';
        case '\f': return 'f';
        case '\r': return 'r';
        case 27: return 'e';
        case '\\': return '\\';
        case '`': return '`';
        default: return '\0';
    }
}

static void append_octal(TextBuffer *output, unsigned char byte, bool before_digit) {
    unsigned digits = before_digit || byte >= 64 ? 3 : byte >= 8 ? 2 : 1;
    char escape[4] = {'\\'};
    for (unsigned index = digits; index > 0; index--) {
        escape[index] = (char)('0' + (byte & 7));
        byte >>= 3;
    }
    text_append_bytes(output, escape, digits + 1);
}

void append_assembly_macro_literal(TextBuffer *output, const char *bytes, size_t length) {
    char quote = quote_for_bytes(bytes, length);
    text_append_bytes(output, &quote, 1);
    if (quote != '`') {
        if (length != 0) {
            text_append_bytes(output, bytes, length);
        }
    } else {
        for (size_t index = 0; index < length; index++) {
            unsigned char byte = (unsigned char)bytes[index];
            char escape = escape_name(byte);
            if (escape != '\0') {
                char named[2] = {'\\', escape};
                text_append_bytes(output, named, sizeof named);
            } else if (byte >= 0x20 && byte < 0x7f) {
                text_append_bytes(output, bytes + index, 1);
            } else {
                bool before_digit = index + 1 < length && bytes[index + 1] >= '0' && bytes[index + 1] <= '7';
                append_octal(output, byte, before_digit);
            }
        }
    }
    text_append_bytes(output, &quote, 1);
}
