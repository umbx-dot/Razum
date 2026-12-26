#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "lexing/source_cursor.h"
#include "lexing/token.h"
#include "parsing/token_stream.h"
#include "syntax/syntax.h"

extern const char *const V3_OPERATORS[];
extern const int V3_OPERATOR_COUNT;

bool v3_is_keyword(const char *word);
bool v3_is_type_name(const char *word);
ValueType v3_type_from_name(const char *name);
Token v3_scan_word(SourceCursor *cursor);
Token v3_scan_operator(SourceCursor *cursor);
Token v3_scan_format(SourceCursor *cursor);
Token v3_scan_token(SourceCursor *cursor);
TokenArray v3_tokenize(const char *text, size_t length);

bool v3_stream_is_type(const TokenStream *stream, int offset);
void v3_parse_file(TokenArray tokens, Program *program, const char *source_path, const char *source_text, bool is_library);
int v3_assignment_operator_at(const TokenStream *stream, int offset);
bool v3_starts_binary_operator(const TokenStream *stream, int offset);
Expression *v3_parse_expression(TokenStream *stream);
Expression *v3_parse_format(const Token *token);
PointerList v3_parse_arguments(TokenStream *stream);
Statement *v3_parse_statement(TokenStream *stream);
Statement *v3_parse_block(TokenStream *stream);
Statement *v3_parse_declaration(TokenStream *stream, bool end_statement);
Statement *v3_parse_for_each(TokenStream *stream, const Token *start);
Statement *v3_parse_simple_statement(TokenStream *stream);
Statement *v3_parse_control_statement(TokenStream *stream);
ValueType v3_parse_type(TokenStream *stream);
bool v3_starts_declaration(const TokenStream *stream);
Shape *v3_parse_shape(TokenStream *stream);
Shape *v3_parse_array_suffix(TokenStream *stream, Shape *element);
Expression *v3_parse_initializer(TokenStream *stream);
Expression *v3_parse_collection_literal(TokenStream *stream, const char *closing, bool mapping);
Expression *v3_parse_postfix(TokenStream *stream, Expression *base);
StructType *v3_parse_struct(TokenStream *stream);
EnumType *v3_parse_enum(TokenStream *stream);
