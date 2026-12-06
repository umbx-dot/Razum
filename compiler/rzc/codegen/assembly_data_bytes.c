#include "codegen/codegen.h"

#include <string.h>

static int hex_value(unsigned char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    return -1;
}

static bool escaped_number(const char **text, unsigned base, unsigned maximum, uint32_t *value) {
    const char *start = *text;
    bool braced = *start == '{';
    const char *at = start + braced;
    *value = 0;
    unsigned digits = 0;
    while (braced || digits < maximum) {
        int digit = hex_value((unsigned char)*at);
        if (digit < 0 || (unsigned)digit >= base) {
            break;
        }
        *value = *value * base + (uint32_t)digit;
        digits++;
        at++;
    }
    if (braced ? *at != '}' : digits == 0) {
        return false;
    }
    *text = at + braced;
    return true;
}

static void append_codepoint(TextBuffer *data, uint32_t value) {
    static const unsigned char prefixes[] = {0, 0, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc};
    unsigned width = value < 0x80 ? 1 : value < 0x800 ? 2 : value < 0x10000 ? 3 :
                     value < 0x200000 ? 4 : value < 0x4000000 ? 5 : 6;
    unsigned char bytes[6];
    for (unsigned index = width - 1; index > 0; index--) {
        bytes[index] = (unsigned char)(0x80 | (value & 0x3f));
        value >>= 6;
    }
    bytes[0] = (unsigned char)(prefixes[width] | value);
    text_append_bytes(data, (const char *)bytes, width);
}

static char escaped_character(char value) {
    switch (value) {
        case 'a': return '\a';
        case 'b': return '\b';
        case 'e': return 27;
        case 'f': return '\f';
        case 'n': return '\n';
        case 'r': return '\r';
        case 't': return '\t';
        case 'v': return '\v';
        default: return value;
    }
}

static bool append_escape(TextBuffer *data, const char **text) {
    if (**text == '\0') {
        return false;
    }
    char escape = *(*text)++;
    bool unicode = escape == 'u' || escape == 'U';
    unsigned base = 0;
    unsigned maximum = 0;
    const char *digits = *text;
    if (escape >= '0' && escape <= '7') {
        base = 8;
        maximum = 3;
        digits--;
    } else if (escape == 'x' || unicode) {
        base = 16;
        maximum = escape == 'x' ? 2 : escape == 'u' ? 4 : 8;
    } else if (escape == 'o' || escape == 'd') {
        base = escape == 'o' ? 8 : 10;
        maximum = 3;
    }
    uint32_t value;
    if (base != 0 && escaped_number(&digits, base, maximum, &value)) {
        *text = digits;
        if (unicode) {
            append_codepoint(data, value);
            return true;
        }
        escape = (char)(unsigned char)value;
    } else if (escape == '^') {
        char control = **text;
        if (control == '\0' || control == '`') {
            return false;
        }
        (*text)++;
        escape = control == '?' ? 0x7f : (char)((unsigned char)control & 0x9f);
    } else {
        escape = escaped_character(escape);
    }
    text_append_bytes(data, &escape, 1);
    return true;
}

const char *assembly_data_bytes(TextBuffer *data, const char *text) {
    char quote = *text++;
    if (quote != '`') {
        const char *end = strchr(text, quote);
        if (end == NULL) {
            return NULL;
        }
        text_append_bytes(data, text, (size_t)(end - text));
        return end + 1;
    }
    while (*text != '`') {
        if (*text == '\0') {
            return NULL;
        }
        char byte = *text++;
        if (byte == '\\') {
            if (!append_escape(data, &text)) {
                return NULL;
            }
        } else {
            text_append_bytes(data, &byte, 1);
        }
    }
    return text + 1;
}
