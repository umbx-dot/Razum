#include "migrate/v3/v3_parse.h"
#include "lexing/lexing.h"

#include <stdlib.h>
#include <string.h>

#include "common/list.h"
#include "common/arena.h"
#include "lexing/vocabulary.h"

Token v3_scan_token(SourceCursor *cursor) {
    char character = cursor_peek(cursor, 0);
    if (character == 'f' && cursor_peek(cursor, 1) == '"') {
        return v3_scan_format(cursor);
    }
    if (is_word_start(character)) {
        return v3_scan_word(cursor);
    }
    if (is_digit(character) || (character == '.' && is_digit(cursor_peek(cursor, 1)))) {
        return scan_number(cursor);
    }
    if (character == '"') {
        return scan_string(cursor);
    }
    if (character == '\'') {
        return scan_char(cursor);
    }
    return v3_scan_operator(cursor);
}

TokenArray v3_tokenize(const char *text, size_t length) {
    SourceCursor cursor = {text, length, 0, 1, 1};
    static const char BYTE_ORDER_MARK[] = "\xEF\xBB\xBF";
    if (length >= 3 && memcmp(text, BYTE_ORDER_MARK, 3) == 0) {
        cursor.position = 3;
    }
    PointerList tokens = {0};
    for (;;) {
        skip_trivia(&cursor);
        Token *token = arena_alloc(sizeof *token);
        if (cursor_at_end(&cursor)) {
            *token = token_at(&cursor, TOKEN_END, cursor.position, cursor.line, cursor.column);
            list_push(&tokens, token);
            break;
        }
        *token = v3_scan_token(&cursor);
        list_push(&tokens, token);
    }
    TokenArray result = {arena_alloc((size_t)tokens.count * sizeof(Token)), tokens.count};
    for (int index = 0; index < tokens.count; index++) {
        result.items[index] = *LIST_AT(tokens, Token, index);
    }
    free(tokens.items);
    return result;
}

