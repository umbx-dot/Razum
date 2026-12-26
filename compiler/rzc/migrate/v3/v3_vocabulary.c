#include "migrate/v3/v3_parse.h"

#include <string.h>

static const char *const V3_KEYWORDS[] = {
    "import", "asm", "if", "else", "while", "for", "return", "break", "continue",
    "true", "false", "struct", "switch", "case", "default", "do", "extern",
    "export", "null", "new", "sizeof", "fn", "const", "enum",
};

static const char *const V3_TYPE_NAMES[] = {
    "void", "bool", "char", "byte", "sbyte", "short", "ushort", "int", "uint",
    "long", "ulong", "float", "double", "string",
};

const char *const V3_OPERATORS[] = {
    "<<=", ">>=",
    "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "->", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>",
    "+", "-", "*", "/", "%", "<", ">", "=", "!", "&", "|", "^", "~", "?", ":", "(", ")", "{", "}", "[", "]", ",", ";", ".",
};

const int V3_OPERATOR_COUNT = (int)(sizeof V3_OPERATORS / sizeof V3_OPERATORS[0]);

static bool in_list(const char *word, const char *const *list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (strcmp(word, list[index]) == 0) {
            return true;
        }
    }
    return false;
}

bool v3_is_keyword(const char *word) {
    return in_list(word, V3_KEYWORDS, sizeof V3_KEYWORDS / sizeof V3_KEYWORDS[0]) || v3_is_type_name(word);
}

bool v3_is_type_name(const char *word) {
    return in_list(word, V3_TYPE_NAMES, sizeof V3_TYPE_NAMES / sizeof V3_TYPE_NAMES[0]);
}

ValueType v3_type_from_name(const char *name) {
    if (strcmp(name, "void") == 0) return TYPE_VOID;
    if (strcmp(name, "bool") == 0) return TYPE_BOOL;
    if (strcmp(name, "char") == 0) return TYPE_CHAR;
    if (strcmp(name, "byte") == 0) return TYPE_BYTE;
    if (strcmp(name, "sbyte") == 0) return TYPE_SBYTE;
    if (strcmp(name, "short") == 0) return TYPE_SHORT;
    if (strcmp(name, "ushort") == 0) return TYPE_USHORT;
    if (strcmp(name, "int") == 0) return TYPE_INT;
    if (strcmp(name, "uint") == 0) return TYPE_UINT;
    if (strcmp(name, "long") == 0) return TYPE_LONG;
    if (strcmp(name, "ulong") == 0) return TYPE_ULONG;
    if (strcmp(name, "float") == 0) return TYPE_FLOAT;
    if (strcmp(name, "double") == 0) return TYPE_DOUBLE;
    if (strcmp(name, "string") == 0) return TYPE_STRING;
    return TYPE_UNKNOWN;
}

bool v3_stream_is_type(const TokenStream *stream, int offset) {
    const Token *token = stream_peek(stream, offset);
    return token->kind == TOKEN_KEYWORD && v3_is_type_name(token->text);
}
