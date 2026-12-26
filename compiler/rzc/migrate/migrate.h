#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

char *migrate_v4_source(const char *source_path, const char *text, size_t length);

void emit_v4_indent(TextBuffer *out, int indent);
void emit_v4_quoted_bytes(TextBuffer *out, const char *bytes, size_t length);
void emit_v4_char_literal(TextBuffer *out, int64_t value);
void emit_v4_format_literal(TextBuffer *out, const Expression *expression);

void emit_v4_shape(TextBuffer *out, const Shape *shape);
bool v4_shape_is_simple_cast(const Shape *shape);

void emit_v4_expression(TextBuffer *out, const Expression *expression, int min_precedence);
void emit_v4_initializer(TextBuffer *out, const Expression *expression, const Shape *target_shape, bool inferred);

void emit_v4_statement(TextBuffer *out, const Statement *statement, int indent);
void emit_v4_block_body(TextBuffer *out, const Statement *block, int indent);
void emit_v4_simple_inline(TextBuffer *out, const Statement *statement);
