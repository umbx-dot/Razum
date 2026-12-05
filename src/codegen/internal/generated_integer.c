#include "codegen/codegen.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

static unsigned numeric_base(char marker) {
    switch (marker) {
        case 'h': case 'H': case 'x': case 'X': return 16;
        case 'd': case 'D': case 't': case 'T': return 10;
        case 'q': case 'Q': case 'o': case 'O': return 8;
        case 'b': case 'B': case 'y': case 'Y': return 2;
        default: return 0;
    }
}

static bool digits_in_base(const char *start, const char *end, unsigned base, uint64_t *value) {
    uint64_t result = 0;
    bool has_digit = false;
    for (const char *at = start; at != end; at++) {
        char c = *at;
        if (c == '_') {
            continue;
        }
        unsigned digit = c >= '0' && c <= '9' ? (unsigned)(c - '0') :
                         c >= 'a' && c <= 'f' ? (unsigned)(c - 'a') + 10 :
                         c >= 'A' && c <= 'F' ? (unsigned)(c - 'A') + 10 : 16;
        if (digit >= base || result > (UINT64_MAX - digit) / base) {
            return false;
        }
        result = result * base + digit;
        has_digit = true;
    }
    *value = result;
    return has_digit;
}

static bool alternate_integer(const char *text, uint64_t *value) {
    const char *end = text + strlen(text);
    if (*text == '$') {
        return digits_in_base(text + 1, end, 16, value);
    }
    if (end - text > 2 && text[0] == '0') {
        unsigned prefix = numeric_base(text[1]);
        if (prefix != 0 && digits_in_base(text + 2, end, prefix, value)) {
            return true;
        }
    }
    unsigned suffix = numeric_base(end[-1]);
    return suffix != 0 ? digits_in_base(text, end - 1, suffix, value) :
                         digits_in_base(text, end, 10, value);
}

bool generated_integer(const char *text, uint64_t *value) {
    if (text[0] == '\'') {
        uint64_t packed = 0;
        unsigned index = 1;
        while (text[index] != 0 && text[index] != '\'' && index <= 8) {
            packed |= (uint64_t)(unsigned char)text[index] << (8 * (index - 1));
            index++;
        }
        if (index == 1 || text[index] != '\'' || text[index + 1] != 0) {
            return false;
        }
        *value = packed;
        return true;
    }
    bool negative = text[0] == '-';
    const char *digits = text + (negative || text[0] == '+');
    const char *initial = digits + (digits[0] == '$');
    if (*initial < '0' || *initial > '9') {
        return false;
    }
    int base = digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X') ? 16 : 10;
    char *end;
    errno = 0;
    uint64_t magnitude = strtoull(digits, &end, base);
    if (*end == '\0' ? errno == ERANGE : !alternate_integer(digits, &magnitude)) {
        return false;
    }
    *value = negative ? 0 - magnitude : magnitude;
    return true;
}
