#include "migrate/v3/v3_parse.h"
#include "lexing/lexing.h"

#include <stdlib.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/list.h"
#include "common/text_buffer.h"
#include "lexing/vocabulary.h"

static TokenArray scan_format_value(SourceCursor *cursor, int line, int column) {
    PointerList parts = {0};
    int braces = 0;
    for (;;) {
        skip_trivia(cursor);
        if (cursor_at_end(cursor)) {
            free(parts.items);
            compile_error(line, column, "an interpolation needs a closing '}'");
        }
        Token *token = arena_alloc(sizeof *token);
        char next = cursor_peek(cursor, 0);
        if (next == '}' && braces == 0) {
            *token = token_at(cursor, TOKEN_END, cursor->position, cursor->line, cursor->column);
            list_push(&parts, token);
            cursor_advance(cursor, 1);
            break;
        }
        braces += next == '{' ? 1 : next == '}' ? -1 : 0;
        *token = v3_scan_token(cursor);
        list_push(&parts, token);
    }
    TokenArray result = {arena_alloc((size_t)parts.count * sizeof(Token)), parts.count};
    for (int index = 0; index < parts.count; index++) {
        result.items[index] = *LIST_AT(parts, Token, index);
    }
    free(parts.items);
    return result;
}

static FormatPart *append_text(FormatPart **tail, TextBuffer *literal, int line, int column) {
    FormatPart *part = arena_alloc(sizeof *part);
    part->bytes = arena_copy_text(literal->length == 0 ? "" : literal->data, literal->length);
    part->length = literal->length;
    part->line = line;
    part->column = column;
    literal->length = 0;
    *tail = part;
    return part;
}

Token v3_scan_format(SourceCursor *cursor) {
    const int line = cursor->line;
    const int column = cursor->column;
    const size_t start = cursor->position;
    FormatPart *parts = NULL;
    FormatPart **tail = &parts;
    TextBuffer literal = {0};
    cursor_advance(cursor, 2);
    while (cursor_peek(cursor, 0) != '"') {
        char next = cursor_peek(cursor, 0);
        if (cursor_at_end(cursor) || next == '\n') {
            free(literal.data);
            compile_error(line, column, "formatted text is never closed with \"");
        }
        if ((next == '{' || next == '}') && cursor_peek(cursor, 1) == next) {
            cursor_advance(cursor, 1);
        } else if (next == '{') {
            if (literal.length > 0) {
                tail = &append_text(tail, &literal, line, column)->next;
            }
            FormatPart *part = arena_alloc(sizeof *part);
            part->line = cursor->line;
            part->column = cursor->column;
            cursor_advance(cursor, 1);
            part->value = scan_format_value(cursor, part->line, part->column);
            *tail = part;
            tail = &part->next;
            continue;
        } else if (next == '}') {
            free(literal.data);
            compile_error(cursor->line, cursor->column, "write '}}' for a literal closing brace");
        } else if (next == '\\') {
            const int escaped = escape_character(cursor_peek(cursor, 1));
            if (escaped < 0) {
                free(literal.data);
                compile_error(cursor->line, cursor->column, "unknown escape in formatted text");
            }
            next = (char)escaped;
            cursor_advance(cursor, 1);
        }
        text_append_bytes(&literal, &next, 1);
        cursor_advance(cursor, 1);
    }
    if (literal.length > 0 || parts == NULL) {
        append_text(tail, &literal, line, column);
    }
    free(literal.data);
    cursor_advance(cursor, 1);
    Token result = token_at(cursor, TOKEN_FORMAT, start, line, column);
    result.format_parts = parts;
    return result;
}
