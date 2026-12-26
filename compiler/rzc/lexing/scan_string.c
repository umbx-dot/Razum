#include "lexing/lexing.h"

#include <stdlib.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/text_buffer.h"
#include "lexing/vocabulary.h"

static int hex_nibble(char character) {
    if (character >= '0' && character <= '9') {
        return character - '0';
    }
    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }
    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }
    return -1;
}

static Token scan_raw_string(SourceCursor *cursor) {
    int line = cursor->line;
    int column = cursor->column;
    size_t start = cursor->position;
    TextBuffer value = {0};
    cursor_advance(cursor, 1);
    while (cursor_peek(cursor, 0) != '`') {
        if (cursor_at_end(cursor)) {
            compile_error(line, column, "raw string is never closed with `");
        }
        char character = cursor_peek(cursor, 0);
        cursor_advance(cursor, 1);
        if (character != '\r') {
            text_append_bytes(&value, &character, 1);
        }
    }
    cursor_advance(cursor, 1);
    Token token = token_at(cursor, TOKEN_STRING, start, line, column);
    token.string_length = value.length;
    token.string_value = arena_copy_text(value.length > 0 ? value.data : "", value.length);
    free(value.data);
    return token;
}

Token scan_string(SourceCursor *cursor) {
    if (cursor_peek(cursor, 0) == '`') {
        return scan_raw_string(cursor);
    }
    int line = cursor->line;
    int column = cursor->column;
    size_t start = cursor->position;
    TextBuffer value = {0};
    cursor_advance(cursor, 1);
    while (cursor_peek(cursor, 0) != '"') {
        if (cursor_at_end(cursor) || cursor_peek(cursor, 0) == '\n') {
            compile_error(line, column, "string is never closed with \"");
        }
        char character = cursor_peek(cursor, 0);
        if (character == '\\') {
            char next = cursor_peek(cursor, 1);
            if (next == 'x') {
                int hi = hex_nibble(cursor_peek(cursor, 2));
                int lo = hex_nibble(cursor_peek(cursor, 3));
                if (hi < 0 || lo < 0) {
                    compile_error(cursor->line, cursor->column, "hex escape \\x needs two hex digits");
                }
                character = (char)((hi << 4) | lo);
                cursor_advance(cursor, 4);
            } else {
                int escaped = escape_character(next);
                if (escaped < 0) {
                    compile_error(cursor->line, cursor->column, "unknown escape \\%c; use \\n \\t \\r \\0 \\\\ \\\" \\' or \\xHH", next);
                }
                character = (char)escaped;
                cursor_advance(cursor, 2);
            }
        } else {
            cursor_advance(cursor, 1);
        }
        text_append_bytes(&value, &character, 1);
    }
    cursor_advance(cursor, 1);
    Token token = token_at(cursor, TOKEN_STRING, start, line, column);
    token.string_length = value.length;
    token.string_value = arena_copy_text(value.length > 0 ? value.data : "", value.length);
    free(value.data);
    return token;
}
