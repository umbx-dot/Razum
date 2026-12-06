#include "dump_syntax.h"

#include <inttypes.h>
#include <string.h>

static void dump_expressions(PointerList values) {
    printf(" [%d", values.count);
    for (int i = 0; i < values.count; i++) {
        dump_expression(LIST_AT(values, Expression, i));
    }
    printf("]");
}

void dump_expression(const Expression *value) {
    if (value == NULL) {
        printf(" -");
        return;
    }
    printf(" (x%d@%d:%d", value->kind, value->line, value->column);
    switch (value->kind) {
        case EXPRESSION_INT:
            printf(" %" PRId64 " %d %d", value->int_literal.value, value->int_literal.literal_type, value->int_literal.too_large);
            break;
        case EXPRESSION_DOUBLE: {
            uint64_t bits;
            memcpy(&bits, &value->double_literal, sizeof bits);
            printf(" %016" PRIx64, bits);
            break;
        }
        case EXPRESSION_STRING:
            dump_bytes(value->string.bytes, value->string.length);
            break;
        case EXPRESSION_NAME:
            dump_string(value->name.name);
            break;
        case EXPRESSION_CALL:
            dump_string(value->call.name);
            dump_expression(value->call.callee);
            dump_expressions(value->call.arguments);
            break;
        case EXPRESSION_UNARY:
        case EXPRESSION_DEREF:
        case EXPRESSION_ADDRESS:
            printf(" %d", value->unary.operator);
            dump_expression(value->unary.operand);
            break;
        case EXPRESSION_BINARY:
            printf(" %d", value->binary.operator);
            dump_expression(value->binary.left);
            dump_expression(value->binary.right);
            break;
        case EXPRESSION_CAST:
            printf(" %d", value->cast.target);
            dump_shape(value->cast.shape);
            dump_expression(value->cast.operand);
            break;
        case EXPRESSION_INDEX:
            dump_expression(value->index.base);
            dump_expression(value->index.index);
            break;
        case EXPRESSION_FIELD:
            dump_expression(value->field.base);
            dump_string(value->field.name);
            break;
        case EXPRESSION_LIST:
            printf(" %d", value->is_format);
            dump_expressions(value->list);
            if (value->literal_keys != NULL) {
                for (int i = 0; i < value->literal_keys->count; i++) {
                    const Token *key = LIST_AT(*value->literal_keys, Token, i);
                    printf(" key@%d:%d", key->line, key->column);
                    dump_bytes(key->string_value, key->string_length);
                }
            }
            break;
        case EXPRESSION_CONDITIONAL:
            dump_expression(value->conditional.condition);
            dump_expression(value->conditional.when_true);
            dump_expression(value->conditional.when_false);
            break;
        case EXPRESSION_NEW:
            dump_shape(value->allocation.element);
            dump_expression(value->allocation.count);
            break;
        case EXPRESSION_SIZEOF:
            dump_shape(value->size_of);
            break;
        case EXPRESSION_FUNCTION:
            break;
    }
    printf(")");
}
