#include "migrate/migrate.h"

#include <stdio.h>

void emit_v4_indent(TextBuffer *out, int indent) {
    for (int i = 0; i < indent; i++) {
        text_append(out, "    ");
    }
}

static void emit_v4_escaped_byte(TextBuffer *out, unsigned char byte, bool in_format) {
    if (byte == '\\') {
        text_append(out, "\\\\");
    } else if (byte == '"') {
        text_append(out, "\\\"");
    } else if (byte == '\n') {
        text_append(out, "\\n");
    } else if (byte == '\r') {
        text_append(out, "\\r");
    } else if (byte == '\t') {
        text_append(out, "\\t");
    } else if (byte == '\0') {
        text_append(out, "\\0");
    } else if (in_format && byte == '{') {
        text_append(out, "{{");
    } else if (in_format && byte == '}') {
        text_append(out, "}}");
    } else if (byte < 0x20 || byte == 0x7F) {
        char escaped[5];
        snprintf(escaped, sizeof escaped, "\\x%02X", (unsigned)byte);
        text_append(out, escaped);
    } else {
        char single = (char)byte;
        text_append_bytes(out, &single, 1);
    }
}

void emit_v4_quoted_bytes(TextBuffer *out, const char *bytes, size_t length) {
    text_append(out, "\"");
    for (size_t i = 0; i < length; i++) {
        emit_v4_escaped_byte(out, (unsigned char)bytes[i], false);
    }
    text_append(out, "\"");
}

void emit_v4_char_literal(TextBuffer *out, int64_t value) {
    unsigned char byte = (unsigned char)value;
    text_append(out, "'");
    if (byte == '\\') {
        text_append(out, "\\\\");
    } else if (byte == '\'') {
        text_append(out, "\\'");
    } else if (byte == '\n') {
        text_append(out, "\\n");
    } else if (byte == '\r') {
        text_append(out, "\\r");
    } else if (byte == '\t') {
        text_append(out, "\\t");
    } else if (byte == '\0') {
        text_append(out, "\\0");
    } else if (byte < 0x20 || byte >= 0x7F) {
        char escaped[5];
        snprintf(escaped, sizeof escaped, "\\x%02X", (unsigned)byte);
        text_append(out, escaped);
    } else {
        char single = (char)byte;
        text_append_bytes(out, &single, 1);
    }
    text_append(out, "'");
}

void emit_v4_format_literal(TextBuffer *out, const Expression *expression) {
    text_append(out, "f\"");
    for (int i = 0; i < expression->list.count; i++) {
        const Expression *part = LIST_AT(expression->list, Expression, i);
        if (part->kind == EXPRESSION_STRING) {
            for (size_t j = 0; j < part->string.length; j++) {
                emit_v4_escaped_byte(out, (unsigned char)part->string.bytes[j], true);
            }
        } else {
            text_append(out, "{");
            emit_v4_expression(out, part, 0);
            text_append(out, "}");
        }
    }
    text_append(out, "\"");
}
