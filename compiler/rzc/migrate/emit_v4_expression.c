#include "migrate/migrate.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lexing/token.h"

static int binary_precedence(Operator op) {
    switch (op) {
        case OP_OR:
            return 1;
        case OP_AND:
            return 2;
        case OP_BIT_OR:
            return 3;
        case OP_BIT_XOR:
            return 4;
        case OP_BIT_AND:
            return 5;
        case OP_EQUAL:
        case OP_NOT_EQUAL:
            return 6;
        case OP_LESS:
        case OP_LESS_EQUAL:
        case OP_GREATER:
        case OP_GREATER_EQUAL:
            return 7;
        case OP_SHIFT_LEFT:
        case OP_SHIFT_RIGHT:
            return 8;
        case OP_ADD:
        case OP_SUBTRACT:
            return 9;
        case OP_MULTIPLY:
        case OP_DIVIDE:
        case OP_REMAINDER:
            return 10;
        default:
            return 11;
    }
}

static int expression_precedence(const Expression *expression) {
    switch (expression->kind) {
        case EXPRESSION_CONDITIONAL:
            return 0;
        case EXPRESSION_BINARY:
            return binary_precedence(expression->binary.operator);
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            return 11;
        case EXPRESSION_CALL:
        case EXPRESSION_INDEX:
        case EXPRESSION_FIELD:
        case EXPRESSION_CAST:
            return 12;
        default:
            return 13;
    }
}

static void emit_v4_double(TextBuffer *out, double value) {
    if (value == 0.0 && signbit(value)) {
        text_append(out, "-0.0");
        return;
    }
    char buffer[64];
    snprintf(buffer, sizeof buffer, "%.17g", value);
    text_append(out, buffer);
    if (strchr(buffer, '.') == NULL && strchr(buffer, 'e') == NULL && strchr(buffer, 'E') == NULL) {
        text_append(out, ".0");
    }
}

static void emit_v4_list(TextBuffer *out, const Expression *expression, bool braces) {
    if (expression->is_format) {
        emit_v4_format_literal(out, expression);
        return;
    }
    if (expression->literal_keys != NULL) {
        text_append(out, "{");
        for (int i = 0; i < expression->list.count; i++) {
            if (i > 0) {
                text_append(out, ", ");
            }
            const Token *key = LIST_AT(*expression->literal_keys, Token, i);
            emit_v4_quoted_bytes(out, key->string_value, key->string_length);
            text_append(out, ": ");
            emit_v4_initializer(out, LIST_AT(expression->list, Expression, i), NULL, !braces);
        }
        text_append(out, "}");
        return;
    }
    text_append(out, braces ? "{" : "[");
    for (int i = 0; i < expression->list.count; i++) {
        if (i > 0) {
            text_append(out, ", ");
        }
        emit_v4_initializer(out, LIST_AT(expression->list, Expression, i), NULL, !braces);
    }
    text_append(out, braces ? "}" : "]");
}

void emit_v4_initializer(TextBuffer *out, const Expression *expression, const Shape *target_shape, bool inferred) {
    if (expression == NULL) {
        return;
    }
    if (expression->kind == EXPRESSION_NEW && expression->allocation.count != NULL && managed_array(target_shape)) {
        text_append(out, "make([]");
        emit_v4_shape(out, expression->allocation.element);
        text_append(out, ", ");
        emit_v4_expression(out, expression->allocation.count, 0);
        text_append(out, ")");
        return;
    }
    if (expression->kind == EXPRESSION_LIST) {
        emit_v4_list(out, expression, !inferred);
        return;
    }
    emit_v4_expression(out, expression, 0);
}

void emit_v4_expression(TextBuffer *out, const Expression *expression, int min_precedence) {
    if (expression == NULL) {
        return;
    }
    int prec = expression_precedence(expression);
    bool wrap = prec < min_precedence;
    if (wrap) {
        text_append(out, "(");
    }
    switch (expression->kind) {
        case EXPRESSION_INT: {
            if (expression->int_literal.literal_type == TYPE_BOOL) {
                text_append(out, expression->int_literal.value != 0 ? "true" : "false");
            } else if (expression->int_literal.literal_type == TYPE_POINTER) {
                text_append(out, "nil");
            } else if (expression->int_literal.literal_type == TYPE_CHAR) {
                emit_v4_char_literal(out, expression->int_literal.value);
            } else if (expression->int_literal.too_large) {
                char buffer[32];
                snprintf(buffer, sizeof buffer, "%" PRIu64, (uint64_t)expression->int_literal.value);
                text_append(out, buffer);
            } else {
                char buffer[32];
                snprintf(buffer, sizeof buffer, "%" PRId64, expression->int_literal.value);
                text_append(out, buffer);
            }
            break;
        }
        case EXPRESSION_DOUBLE:
            emit_v4_double(out, expression->double_literal);
            break;
        case EXPRESSION_STRING:
            emit_v4_quoted_bytes(out, expression->string.bytes, expression->string.length);
            break;
        case EXPRESSION_NAME:
            text_append(out, expression->name.name);
            break;
        case EXPRESSION_LIST:
            emit_v4_list(out, expression, false);
            break;
        case EXPRESSION_CALL:
            if (expression->call.callee != NULL) {
                emit_v4_expression(out, expression->call.callee, 12);
            } else {
                text_append(out, expression->call.name);
            }
            text_append(out, "(");
            for (int i = 0; i < expression->call.arguments.count; i++) {
                if (i > 0) {
                    text_append(out, ", ");
                }
                emit_v4_expression(out, LIST_AT(expression->call.arguments, Expression, i), 0);
            }
            text_append(out, ")");
            break;
        case EXPRESSION_INDEX:
            emit_v4_expression(out, expression->index.base, 12);
            text_append(out, "[");
            emit_v4_expression(out, expression->index.index, 0);
            text_append(out, "]");
            break;
        case EXPRESSION_FIELD:
            emit_v4_expression(out, expression->field.base, 12);
            text_append(out, ".");
            text_append(out, expression->field.name);
            break;
        case EXPRESSION_UNARY: {
            const Expression *op = expression->unary.operand;
            bool need_paren = op->kind == EXPRESSION_UNARY && expression->unary.operator == OP_NEGATE &&
                              op->unary.operator == OP_NEGATE;
            text_append(out, operator_text(expression->unary.operator));
            if (need_paren) {
                text_append(out, "(");
                emit_v4_expression(out, op, 0);
                text_append(out, ")");
            } else {
                emit_v4_expression(out, op, 11);
            }
            break;
        }
        case EXPRESSION_ADDRESS:
            text_append(out, "&");
            emit_v4_expression(out, expression->unary.operand, 11);
            break;
        case EXPRESSION_DEREF:
            text_append(out, "*");
            emit_v4_expression(out, expression->unary.operand, 11);
            break;
        case EXPRESSION_CAST:
            if (v4_shape_is_simple_cast(expression->cast.shape)) {
                emit_v4_shape(out, expression->cast.shape);
            } else {
                text_append(out, "(");
                emit_v4_shape(out, expression->cast.shape);
                text_append(out, ")");
            }
            text_append(out, "(");
            emit_v4_expression(out, expression->cast.operand, 0);
            text_append(out, ")");
            break;
        case EXPRESSION_NEW:
            text_append(out, "new(");
            emit_v4_shape(out, expression->allocation.element);
            if (expression->allocation.count != NULL) {
                text_append(out, ", ");
                emit_v4_expression(out, expression->allocation.count, 0);
            }
            text_append(out, ")");
            break;
        case EXPRESSION_SIZEOF:
            text_append(out, "sizeof(");
            emit_v4_shape(out, expression->size_of);
            text_append(out, ")");
            break;
        case EXPRESSION_BINARY:
            emit_v4_expression(out, expression->binary.left, prec);
            text_append(out, " ");
            text_append(out, operator_text(expression->binary.operator));
            text_append(out, " ");
            emit_v4_expression(out, expression->binary.right, prec + 1);
            break;
        case EXPRESSION_CONDITIONAL:
            emit_v4_expression(out, expression->conditional.condition, 1);
            text_append(out, " ? ");
            emit_v4_expression(out, expression->conditional.when_true, 1);
            text_append(out, " : ");
            emit_v4_expression(out, expression->conditional.when_false, 0);
            break;
        case EXPRESSION_FUNCTION:
            text_append(out, expression->function_value != NULL ? expression->function_value->name : "nil");
            break;
        case EXPRESSION_TYPE_ASSERT:
            emit_v4_expression(out, expression->type_assert.operand, 11);
            text_append(out, ".(");
            emit_v4_shape(out, expression->type_assert.target);
            text_append(out, ")");
            break;
    }
    if (wrap) {
        text_append(out, ")");
    }
}
