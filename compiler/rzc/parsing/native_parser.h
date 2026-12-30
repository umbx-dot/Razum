#pragma once

#include "parsing/parsing.h"

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#include "common/diagnostics.h"

enum { PARSE_STATEMENT_BASE = 32 };

enum ParsedItem {
    PARSED_PROGRAM = 48,
    PARSED_IMPORT,
    PARSED_RECORD,
    PARSED_RECORD_FIELD,
    PARSED_ENUM,
    PARSED_ENUM_MEMBER,
    PARSED_GLOBAL,
    PARSED_FUNCTION,
    PARSED_INTERFACE = 61,
    PARSED_IFACE_METHOD = 62,
    PARSED_IFACE_EMBED = 63,
};

enum ParserError {
    PARSE_GROW = 1,
    PARSE_MESSAGE,
    PARSE_FOUND,
    PARSE_EXPECT_OPERATOR,
    PARSE_EXPECT_NAME,
    PARSE_NEGATIVE_OVERFLOW,
    PARSE_POINTER_PREFIX,
    PARSE_ARRAY_SIZE,
    PARSE_UNCLOSED_BLOCK,
    PARSE_CONST_VALUE,
    PARSE_SIZED_PARAMETER,
    PARSE_BORROW_PARAMETER,
    PARSE_NO_MEMBERS,
    PARSE_EXTERN_NAME,
};

typedef struct {
    TokenStream *stream;
    Program *program;
    const char *source_path;
    const char *source_text;
    bool is_library;
    bool checked_by_default;
    ParseNode *nodes;
    ParseNode *initial_nodes;
    int capacity;
} ItemContext;

void parse_native_item(void *data);
void materialize_item(ItemContext *context, int index);
char *copy_dll_name(const char *text, size_t length);
Expression *materialize_expression(const ParseNode *nodes, int index);
Shape *materialize_shape(const ParseNode *nodes, int index);
Statement *materialize_statement(const ParseNode *nodes, int index);
noreturn void parse_native_error(TokenStream *stream, const ParserResult *result);
#endif
