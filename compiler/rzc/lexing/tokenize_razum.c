#include "lexing/lexing.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include <limits.h>
#include <stdlib.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "native_frontend.h"

enum {
    LEX_ESCAPE = 1,
    LEX_NUMBER_SUFFIX = 2,
    LEX_INT_LIMIT = 3,
    LEX_DOUBLE_LIMIT = 4,
    LEX_OPERATOR_ERROR = 5,
    LEX_LITERAL_PART = 10,
    LEX_VALUE_PART = 11,
    LEX_GROW = 2,
};

typedef struct {
    const char *source;
    const LexToken *items;
    const char *text;
} LexImage;

static char single_chars[256][2];
static bool single_chars_ready = false;
static LexToken *scratch_items = NULL;
static size_t scratch_items_cap = 0;
static unsigned char *scratch_text = NULL;
static size_t scratch_text_cap = 0;

static const char *token_text_slice(const char *src, size_t len) {
    if (len == 1) {
        if (!single_chars_ready) {
            for (int c = 0; c < 256; c++) {
                single_chars[c][0] = (char)c;
                single_chars[c][1] = '\0';
            }
            single_chars_ready = true;
        }
        return single_chars[(unsigned char)src[0]];
    }
    if (len == 0) {
        return "";
    }
    return arena_copy_text(src, len);
}

static noreturn void lex_diagnostic(const char *source, size_t length, const LexReport *report) {
    const char *detail = (size_t)report->error_start < length ? source + report->error_start : "";
    unsigned char character = (unsigned char)*detail;
    int line = report->error_line;
    int column = report->error_column;
    switch (report->error_kind) {
        case LEX_ESCAPE:
            compile_error(line, column, "unknown escape \\%c; use \\n \\t \\r \\0 \\\\ \\\" or \\'", character);
        case LEX_NUMBER_SUFFIX:
            compile_error(line, column, "a number cannot be followed directly by '%c'", character);
        case LEX_INT_LIMIT:
            compile_error(line, column, "%.*s does not fit in 64 bits; the largest number is 18446744073709551615",
                          report->error_size, detail);
        case LEX_DOUBLE_LIMIT:
            compile_error(line, column, "%.*s is too large for a double", report->error_size, detail);
        case LEX_OPERATOR_ERROR:
            if (character < 0x20 || character >= 0x7f) {
                compile_error(line, column, "unexpected byte 0x%02X", (unsigned)character);
            }
            compile_error(line, column, "unexpected character '%c'", character);
        default:
            compile_error(line, column, "%s", report->message);
    }
}

static TokenArray materialize_tokens(LexImage image, int first, int end);

static FormatPart *materialize_format(LexImage image, int first, int end) {
    FormatPart *parts = NULL;
    FormatPart **tail = &parts;
    for (int i = first; i < end; i = image.items[i].next) {
        const LexToken *raw = &image.items[i];
        FormatPart *part = arena_alloc(sizeof *part);
        part->line = raw->line;
        part->column = raw->column;
        if (raw->kind == LEX_LITERAL_PART) {
            part->length = (size_t)raw->value_size;
            part->bytes = arena_copy_text(image.text + raw->value, part->length);
        } else if (raw->kind == LEX_VALUE_PART) {
            part->value = materialize_tokens(image, i + 1, raw->next);
        }
        *tail = part;
        tail = &part->next;
    }
    return parts;
}

static TokenArray materialize_tokens(LexImage image, int first, int end) {
    int count = 0;
    for (int i = first; i < end; i = image.items[i].next) {
        count++;
    }
    TokenArray tokens = {arena_alloc((size_t)count * sizeof(Token)), count};
    int index = 0;
    for (int i = first; i < end; i = image.items[i].next) {
        const LexToken *raw = &image.items[i];
        Token *token = &tokens.items[index++];
        token->kind = (TokenKind)raw->kind;
        token->line = raw->line;
        token->column = raw->column;
        token->text = token_text_slice(image.source + raw->start, (size_t)raw->size);
        token->int_value = raw->integer;
        if (token->kind == TOKEN_STRING) {
            token->string_length = (size_t)raw->value_size;
            token->string_value = arena_copy_text(image.text + raw->value, token->string_length);
        } else if (token->kind == TOKEN_FORMAT) {
            token->format_parts = materialize_format(image, i + 1, raw->next);
        } else if (token->kind == TOKEN_DOUBLE) {
            token->double_value = strtod(token->text, NULL);
        }
    }
    return tokens;
}

TokenArray tokenize(const char *source, size_t length) {
    if (length >= INT_MAX) {
        return tokenize_reference(source, length);
    }
    size_t need_text = length + 1;
    if (need_text > scratch_text_cap) {
        size_t cap = scratch_text_cap == 0 ? 32768 : scratch_text_cap;
        while (cap < need_text) {
            cap *= 2;
        }
        unsigned char *grown = realloc(scratch_text, cap);
        if (grown == NULL) {
            fatal_error("out of memory");
        }
        scratch_text = grown;
        scratch_text_cap = cap;
    }
    size_t capacity = length / 2 + 64;
    if (capacity < 4096) {
        capacity = 4096;
    }
    for (;;) {
        if (capacity > scratch_items_cap) {
            size_t cap = scratch_items_cap == 0 ? 4096 : scratch_items_cap;
            while (cap < capacity) {
                cap *= 2;
            }
            LexToken *grown = realloc(scratch_items, cap * sizeof *scratch_items);
            if (grown == NULL) {
                fatal_error("out of memory");
            }
            scratch_items = grown;
            scratch_items_cap = cap;
        }
        LexReport report = {0};
        int status = rzc_lex_tokens((uint8_t *)source, (int)length, scratch_items, (int64_t)scratch_items_cap,
                                    scratch_text, (int64_t)scratch_text_cap, &report);
        if (status == 0) {
            LexImage image = {source, scratch_items, (const char *)scratch_text};
            return materialize_tokens(image, 0, report.count);
        }
        if (status != LEX_GROW) {
            lex_diagnostic(source, length, &report);
        }
        if (scratch_items_cap >= length + 1) {
            fatal_error("too many tokens");
        }
        capacity = scratch_items_cap > (length + 1) / 2 ? length + 1 : scratch_items_cap * 2;
    }
}
#endif
