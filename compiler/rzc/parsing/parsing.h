#pragma once

#include "parsing/token_stream.h"
#include "syntax/syntax.h"

void parse_file(TokenArray tokens, Program *program, const char *source_path, const char *source_text, bool is_library);

int assignment_operator_at(const TokenStream *stream, int offset);
bool starts_binary_operator(const TokenStream *stream, int offset);
Expression *parse_expression(TokenStream *stream);
Expression *parse_unary(TokenStream *stream);
Expression *parse_format(const Token *token);
PointerList parse_arguments(TokenStream *stream);
Statement *parse_statement(TokenStream *stream);
Statement *parse_block(TokenStream *stream);
Statement *parse_declaration(TokenStream *stream, bool end_statement);
Statement *parse_for_each(TokenStream *stream, const Token *start);
Statement *parse_simple_statement(TokenStream *stream);
Statement *parse_control_statement(TokenStream *stream);
ValueType parse_type(TokenStream *stream);
bool starts_declaration(const TokenStream *stream);
bool starts_type_shape(const TokenStream *stream, int offset);
bool starts_generic_brackets(const TokenStream *stream, int offset, const char *after_op);
bool starts_postfix_try(const TokenStream *stream);
PointerList parse_type_params(TokenStream *stream);
PointerList parse_type_args(TokenStream *stream);
Shape *parse_shape(TokenStream *stream);
Expression *parse_initializer(TokenStream *stream);
Expression *parse_collection_literal(TokenStream *stream, const char *closing, bool mapping);
Expression *parse_postfix(TokenStream *stream, Expression *base);
StructType *parse_struct(TokenStream *stream, const Token *start, const Token *name);
InterfaceType *parse_interface(TokenStream *stream, const Token *start, const Token *name);
EnumType *parse_enum(TokenStream *stream, const Token *start, const Token *name);
