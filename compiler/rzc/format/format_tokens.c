#include "format/format_internal.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

#ifndef RAZUM_NATIVE_FRONTEND
static bool is_ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool is_ident_part(char c) {
    return is_ident_start(c) || (c >= '0' && c <= '9');
}
#endif

bool format_tok_eq(FmtToken t, const char *s) {
    size_t n = strlen(s);
    return t.length == n && memcmp(t.start, s, n) == 0;
}

bool format_is_keyword_with_space(FmtToken t) {
    static const char *const LIST[] = {
        "import", "if", "else", "for", "switch", "case", "return", "defer",
        "go", "var", "const", "type", "export", "extern", "range", "struct", "enum",
    };
    for (size_t i = 0; i < sizeof LIST / sizeof LIST[0]; i++) {
        if (format_tok_eq(t, LIST[i])) {
            return true;
        }
    }
    return false;
}

bool format_is_assign_or_spaced_op(FmtToken t) {
    static const char *const OPS[] = {
        ":=", "=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=",
        "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "+", "/", "%", "<", ">", "|", "^", "?",
    };
    for (size_t i = 0; i < sizeof OPS / sizeof OPS[0]; i++) {
        if (format_tok_eq(t, OPS[i])) {
            return true;
        }
    }
    return false;
}

bool format_prev_allows_unary(bool has_prev, FmtToken prev) {
    if (!has_prev) {
        return true;
    }
    if (prev.kind == FT_WORD) {
        return format_tok_eq(prev, "return") || format_tok_eq(prev, "case") || format_tok_eq(prev, "if") ||
               format_tok_eq(prev, "for") || format_tok_eq(prev, "switch") || format_tok_eq(prev, "else") ||
               format_tok_eq(prev, "defer") || format_tok_eq(prev, "go") || format_tok_eq(prev, "range") ||
               format_tok_eq(prev, "var") || format_tok_eq(prev, "const");
    }
    if (prev.kind == FT_OP) {
        return !format_tok_eq(prev, ")") && !format_tok_eq(prev, "]") && !format_tok_eq(prev, "}") &&
               !format_tok_eq(prev, "++") && !format_tok_eq(prev, "--");
    }
    return false;
}

#ifndef RAZUM_NATIVE_FRONTEND
static size_t match_op(const char *p, size_t rem) {
    static const char *const MULTI[] = {
        "<<=", ">>=", ":=", "++", "--", "+=", "-=", "*=", "/=", "%=",
        "&=", "|=", "^=", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "?*",
    };
    for (size_t i = 0; i < sizeof MULTI / sizeof MULTI[0]; i++) {
        size_t n = strlen(MULTI[i]);
        if (rem >= n && memcmp(p, MULTI[i], n) == 0) {
            return n;
        }
    }
    return 1;
}
#endif

int format_lex_line(const char *line, size_t len, FmtToken *out, int cap) {
#ifdef RAZUM_NATIVE_FRONTEND
    return (int)rzc_fmt_lex_line((uint8_t *)(uintptr_t)line, (int64_t)len, (NativeFmtToken *)out, (int32_t)cap);
#else
    int count = 0;
    size_t i = 0;
    while (i < len && count < cap) {
        while (i < len && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) {
            i++;
        }
        if (i >= len) {
            break;
        }
        if (line[i] == '/' && i + 1 < len && line[i + 1] == '/') {
            size_t end = len;
            while (end > i && (line[end - 1] == ' ' || line[end - 1] == '\t' || line[end - 1] == '\r')) {
                end--;
            }
            out[count++] = (FmtToken){FT_COMMENT, line + i, end - i};
            break;
        }
        if (line[i] == '/' && i + 1 < len && line[i + 1] == '*') {
            size_t start = i;
            i += 2;
            while (i + 1 < len && !(line[i] == '*' && line[i + 1] == '/')) {
                i++;
            }
            if (i + 1 < len) {
                i += 2;
            } else {
                i = len;
            }
            out[count++] = (FmtToken){FT_COMMENT, line + start, i - start};
            continue;
        }
        if ((line[i] == 'f' && i + 1 < len && line[i + 1] == '"') || line[i] == '"') {
            size_t start = i;
            if (line[i] == 'f') {
                i++;
            }
            i++;
            while (i < len && line[i] != '"') {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                } else {
                    i++;
                }
            }
            if (i < len) {
                i++;
            }
            out[count++] = (FmtToken){FT_STRING, line + start, i - start};
            continue;
        }
        if (line[i] == '`') {
            size_t start = i;
            i++;
            while (i < len && line[i] != '`') {
                i++;
            }
            if (i < len) {
                i++;
            }
            out[count++] = (FmtToken){FT_STRING, line + start, i - start};
            continue;
        }
        if (line[i] == '\'') {
            size_t start = i;
            i++;
            while (i < len && line[i] != '\'') {
                if (line[i] == '\\' && i + 1 < len) {
                    i += 2;
                } else {
                    i++;
                }
            }
            if (i < len) {
                i++;
            }
            out[count++] = (FmtToken){FT_CHAR, line + start, i - start};
            continue;
        }
        if (is_ident_start(line[i])) {
            size_t start = i;
            while (i < len && is_ident_part(line[i])) {
                i++;
            }
            out[count++] = (FmtToken){FT_WORD, line + start, i - start};
            continue;
        }
        if (line[i] >= '0' && line[i] <= '9') {
            size_t start = i;
            while (i < len && (is_ident_part(line[i]) || line[i] == '.')) {
                if ((line[i] == 'e' || line[i] == 'E') && i + 1 < len && (line[i + 1] == '+' || line[i + 1] == '-')) {
                    i += 2;
                } else {
                    i++;
                }
            }
            out[count++] = (FmtToken){FT_NUMBER, line + start, i - start};
            continue;
        }
        size_t n = match_op(line + i, len - i);
        out[count++] = (FmtToken){FT_OP, line + i, n};
        i += n;
    }
    return count;
#endif
}
