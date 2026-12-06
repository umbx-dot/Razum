#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "lexing/lexing.h"

typedef struct {
    const char *source;
    size_t length;
    TokenArray tokens;
} LexSource;

static void scan(void *context) {
    LexSource *input = context;
    input->tokens = tokenize(input->source, input->length);
}

static void dump_bytes(const char *text, size_t size) {
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < size; i++) {
        unsigned char byte = (unsigned char)text[i];
        putchar(digits[byte >> 4]);
        putchar(digits[byte & 15]);
    }
}

static void dump_tokens(TokenArray tokens, size_t *count, bool display) {
    for (int i = 0; i < tokens.count; i++) {
        const Token *token = &tokens.items[i];
        (*count)++;
        if (display) {
            printf("%d\t%d\t%d\t", (int)token->kind, token->line, token->column);
            dump_bytes(token->text, strlen(token->text));
            if (token->kind == TOKEN_INT || token->kind == TOKEN_CHAR) {
                printf("\t%" PRIu64, token->int_value);
            } else if (token->kind == TOKEN_STRING) {
                putchar('\t');
                dump_bytes(token->string_value, token->string_length);
            }
            putchar('\n');
        }
        if (token->kind != TOKEN_FORMAT) {
            continue;
        }
        for (const FormatPart *part = token->format_parts; part != NULL; part = part->next) {
            (*count)++;
            if (part->bytes == NULL) {
                if (display) {
                    printf("11\t%d\t%d\t\n", part->line, part->column);
                }
                dump_tokens(part->value, count, display);
                if (display) {
                    puts(")");
                }
            } else if (display) {
                printf("10\t%d\t%d\t", part->line, part->column);
                dump_bytes(part->bytes, part->length);
                putchar('\n');
            }
        }
        if (display) {
            puts(")");
        }
    }
}

int main(int argc, char **argv) {
    bool repeat = argc == 4 && strcmp(argv[1], "--repeat") == 0;
    int runs = repeat ? atoi(argv[2]) : 1;
    if (argc < 2 || runs < 1) {
        return 2;
    }
    int failed = 0;
    for (int i = repeat ? 3 : 1; i < argc; i++) {
        Arena input_arena = {0};
        Arena token_arena = {0};
        Arena *previous = arena_select(&input_arena);
        LexSource input = {0};
        input.source = read_file(argv[i], &input.length);
        if (input.source == NULL) {
            fputs("cannot read source\n", stderr);
            return 2;
        }
        if (!repeat) {
            puts("@");
        }
        arena_select(&token_arena);
        diagnostic_source_path = argv[i];
        diagnostic_count = 0;
        bool okay = true;
        for (int iteration = 0; iteration < runs; iteration++) {
            if (iteration != 0) {
                arena_clear(&token_arena);
            }
            if (!diagnostic_try(scan, &input)) {
                failed = 1;
                okay = false;
                break;
            }
        }
        if (okay) {
            size_t count = 0;
            dump_tokens(input.tokens, &count, !repeat);
            if (repeat) {
                printf("%zu\n", count);
            }
        }
        arena_select(previous);
        arena_clear(&token_arena);
        arena_clear(&input_arena);
    }
    return failed;
}
