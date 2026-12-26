#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    FT_WORD,
    FT_NUMBER,
    FT_STRING,
    FT_CHAR,
    FT_OP,
    FT_COMMENT,
} FmtKind;

typedef struct {
    FmtKind kind;
    const char *start;
    size_t length;
} FmtToken;

bool format_tok_eq(FmtToken t, const char *s);
bool format_is_keyword_with_space(FmtToken t);
bool format_is_assign_or_spaced_op(FmtToken t);
bool format_prev_allows_unary(bool has_prev, FmtToken prev);
int format_lex_line(const char *line, size_t len, FmtToken *out, int cap);
bool format_needs_space_between(const FmtToken *tokens, int count, int i, bool in_case_line, bool in_import_block);
