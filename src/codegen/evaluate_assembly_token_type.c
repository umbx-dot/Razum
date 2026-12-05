#include "codegen/assembly_macros.h"

#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"

typedef enum {
    TOKEN_OTHER, TOKEN_IDENTIFIER, TOKEN_INTEGER, TOKEN_STRING
} TokenType;

static bool digit(char value) {
    return value >= '0' && value <= '9';
}

static bool alphabetic(char value) {
    char lower = assembly_ascii_lower(value);
    return lower >= 'a' && lower <= 'z';
}

static bool identifier_character(char value) {
    return alphabetic(value) || digit(value) || (value != '\0' && strchr("_.$@#~?", value) != NULL);
}

static const char *spaces(const char *text, const char *end) {
    while (text < end && (*text == ' ' || *text == '\t' || *text == '\r')) {
        text++;
    }
    return text;
}

static bool fractional_digit(char value, bool hex) {
    char lower = assembly_ascii_lower(value);
    return digit(value) || lower == 'p' || lower == 'e' || (hex && lower >= 'a' && lower <= 'f');
}

static const char *number_end(const char *text, const char *end, TokenType *type) {
    bool hex = *text == '$';
    bool exponent = false;
    bool floating = false;
    text += hex;
    while (text < end) {
        char lower = assembly_ascii_lower(*text);
        if (lower == '.') {
            if (text + 1 == end || !fractional_digit(text[1], hex)) {
                break;
            }
            floating = true;
        } else if (lower == 'x' || lower == 'h') {
            hex = true;
        } else if (lower == 'p' || (lower == 'e' && !hex)) {
            exponent |= lower == 'e';
            floating |= lower == 'p';
            if (text + 1 < end && (text[1] == '+' || text[1] == '-')) {
                text++;
                floating = true;
            }
        } else if (!alphabetic(lower) && !digit(lower) && lower != '_') {
            break;
        }
        text++;
    }
    *type = floating || (exponent && !hex) ? TOKEN_OTHER : TOKEN_INTEGER;
    return text;
}

static const char *token_end(const char *text, const char *end, TokenType *type) {
    char first = *text;
    char second = text + 1 < end ? text[1] : '\0';
    if (first == '\'' || first == '"' || first == '`') {
        *type = TOKEN_STRING;
        return assembly_quote_end(text, end);
    }
    if (digit(first) || (first == '$' && digit(second))) {
        return number_end(text, end, type);
    }
    bool dollar_identifier = first == '$' && identifier_character(second) &&
                             (second != '$' || (end - text > 2 && identifier_character(text[2])));
    if (alphabetic(first) || strchr("_.@", first) != NULL || dollar_identifier ||
        (first == '?' && identifier_character(second))) {
        if (first == '_' && second == '_') {
            return NULL;
        }
        *type = TOKEN_IDENTIFIER;
        while (++text < end && identifier_character(*text)) {
        }
        return text;
    }
    *type = TOKEN_OTHER;
    if ((unsigned char)first >= 128 ||
        (first == '%' && (identifier_character(second) || (second != '\0' && strchr("![{", second) != NULL) ||
                          (second == '%' && end - text > 2 && identifier_character(text[2]))))) {
        return NULL;
    }
    if ((first == '<' && (second == '<' || second == '=' || second == '>')) ||
        (first == '>' && (second == '>' || second == '=')) ||
        ((first == '=' || first == '!') && second == '=') ||
        (first == second && strchr("&|^/%$", first) != NULL)) {
        if (end - text > 2 && ((first == '<' && text[2] == second && second == '<') ||
            (first == '>' && second == '>' && text[2] == '>') ||
            (first == '<' && second == '=' && text[2] == '>'))) {
            return text + 3;
        }
        return text + 2;
    }
    return text + 1;
}

bool evaluate_assembly_token_type(const AssemblyMacros *macros, const char *line, const char *end,
                                  AssemblyTokenTest test, bool *matches) {
    TextBuffer expanded = {0};
    bool valid = expand_assembly_tokens(&expanded, macros, line, end, ASSEMBLY_EXPAND_USE);
    if (valid) {
        end = expanded.data + expanded.length;
        const char *start = spaces(expanded.data, end);
        if (test == ASSEMBLY_TEST_NUMBER) {
            while (start < end && (*start == '+' || *start == '-')) {
                start = spaces(start + 1, end);
            }
        }
        *matches = test == ASSEMBLY_TEST_EMPTY && start == end;
        if (start < end) {
            TokenType type;
            const char *after = token_end(start, end, &type);
            valid = after != NULL;
            if (valid) {
                const char *rest = spaces(after, end);
                *matches = (test == ASSEMBLY_TEST_IDENTIFIER && type == TOKEN_IDENTIFIER) ||
                           (test == ASSEMBLY_TEST_NUMBER && type == TOKEN_INTEGER) ||
                           (test == ASSEMBLY_TEST_STRING && type == TOKEN_STRING) ||
                           (test == ASSEMBLY_TEST_SINGLE && rest == end);
                while (test == ASSEMBLY_TEST_SINGLE && rest < end) {
                    after = token_end(rest, end, &type);
                    if (after == NULL) {
                        valid = false;
                        break;
                    }
                    rest = spaces(after, end);
                }
            }
        }
    }
    free(expanded.data);
    return valid;
}
