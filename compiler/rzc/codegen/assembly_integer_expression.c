#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

typedef enum {
    OR, XOR, AND, EQ, NE, LE, LT, GE, GT, BIT_OR, BIT_XOR, BIT_AND,
    SHL, SHR, SAR, ADD, SUB, MUL, DIV, REM, SIGNED_DIV, SIGNED_REM
} Operation;

typedef struct {
    const char *text;
    unsigned precedence;
    Operation operation;
} ExpressionOperator;

static const char *skip_space(const char *text) {
    while (*text == ' ' || *text == '\t' || *text == '\r') {
        text++;
    }
    return text;
}

static const ExpressionOperator *operator_at(const char *text) {
    static const ExpressionOperator operators[] = {
        {"||", 1, OR}, {"^^", 2, XOR}, {"&&", 3, AND},
        {"==", 4, EQ}, {"!=", 4, NE}, {"<>", 4, NE}, {"<=", 4, LE}, {">=", 4, GE},
        {"<<", 8, SHL}, {">>>", 8, SAR}, {">>", 8, SHR},
        {"=", 4, EQ}, {"<", 4, LT}, {">", 4, GT},
        {"|", 5, BIT_OR}, {"^", 6, BIT_XOR}, {"&", 7, BIT_AND},
        {"+", 9, ADD}, {"-", 9, SUB}, {"*", 10, MUL},
        {"//", 10, SIGNED_DIV}, {"%%", 10, SIGNED_REM}, {"/", 10, DIV}, {"%", 10, REM}
    };
    for (size_t index = 0; index < sizeof operators / sizeof *operators; index++) {
        const ExpressionOperator *op = &operators[index];
        if (strncmp(text, op->text, strlen(op->text)) == 0) {
            return op;
        }
    }
    return NULL;
}

static bool calculate(Operation op, uint64_t *value, uint64_t right) {
    const uint64_t sign = UINT64_C(1) << 63;
    uint64_t left = *value;
    uint64_t difference = left - right;
    bool negative_difference = (difference & sign) != 0;
    unsigned shift = (unsigned)(right & 63);
    switch (op) {
        case OR: *value = left != 0 || right != 0; break;
        case XOR: *value = (left != 0) != (right != 0); break;
        case AND: *value = left != 0 && right != 0; break;
        case EQ: *value = left == right; break;
        case NE: *value = left != right; break;
        case LE: *value = negative_difference || difference == 0; break;
        case LT: *value = negative_difference; break;
        case GE: *value = !negative_difference; break;
        case GT: *value = !negative_difference && difference != 0; break;
        case BIT_OR: *value = left | right; break;
        case BIT_XOR: *value = left ^ right; break;
        case BIT_AND: *value = left & right; break;
        case SHL: *value = left << shift; break;
        case SHR: *value = left >> shift; break;
        case SAR: *value = (left & sign) == 0 ? left >> shift : ~(~left >> shift); break;
        case ADD: *value = left + right; break;
        case SUB: *value = left - right; break;
        case MUL: *value = left * right; break;
        case DIV: case REM:
            if (right == 0) {
                return false;
            }
            *value = op == DIV ? left / right : left % right;
            break;
        case SIGNED_DIV: case SIGNED_REM: {
            if (right == 0 || (left == sign && right == UINT64_MAX)) {
                return false;
            }
            bool negative_left = (left & sign) != 0;
            bool negative_right = (right & sign) != 0;
            left = negative_left ? 0 - left : left;
            right = negative_right ? 0 - right : right;
            uint64_t magnitude = op == SIGNED_DIV ? left / right : left % right;
            bool negative = op == SIGNED_DIV ? negative_left != negative_right : negative_left;
            *value = negative ? 0 - magnitude : magnitude;
            break;
        }
    }
    return true;
}

static bool expression(const char **at, unsigned minimum, unsigned depth, uint64_t *value);

static bool character_value(const char *text, const char **at, uint64_t *value) {
    const char *end = assembly_quote_end(text, text + strlen(text));
    if (end == NULL) {
        return false;
    }
    const char *bytes = text + 1;
    size_t length = (size_t)(end - text - 2);
    TextBuffer decoded = {0};
    bool valid = true;
    if (*text == '`' && memchr(bytes, '\\', length) != NULL) {
        valid = assembly_data_bytes(&decoded, text) == end;
        bytes = decoded.data;
        length = decoded.length;
    }
    valid = valid && length != 0 && length <= 8;
    if (valid) {
        *value = 0;
        for (size_t index = 0; index < length; index++) {
            *value |= (uint64_t)(unsigned char)bytes[index] << (8 * index);
        }
        *at = end;
    }
    free(decoded.data);
    return valid;
}

static bool primary(const char **at, unsigned depth, uint64_t *value) {
    const char *text = skip_space(*at);
    char first = *text;
    if (depth == 64 || first == '\0') {
        return false;
    }
    if (first == '(') {
        text++;
        if (!expression(&text, 1, depth + 1, value) || *text != ')') {
            return false;
        }
        *at = text + 1;
        return true;
    }
    if (first == '-' || first == '+' || first == '~' || first == '!') {
        *at = text + 1;
        if (!primary(at, depth + 1, value)) {
            return false;
        }
        if (first != '+') {
            *value = first == '-' ? 0 - *value : first == '~' ? ~*value : *value == 0;
        }
        return true;
    }
    if (first == '\'' || first == '"' || first == '`') {
        return character_value(text, at, value);
    }
    const char *end = text + (first == '$');
    while ((*end >= '0' && *end <= '9') || (*end >= 'a' && *end <= 'z') ||
           (*end >= 'A' && *end <= 'Z') || *end == '_') {
        end++;
    }
    char number[512];
    size_t size = (size_t)(end - text);
    if (size == 0 || size >= sizeof number) {
        return false;
    }
    memcpy(number, text, size);
    number[size] = '\0';
    *at = end;
    return generated_integer(number, value);
}

static bool expression(const char **at, unsigned minimum, unsigned depth, uint64_t *value) {
    if (!primary(at, depth, value)) {
        return false;
    }
    for (;;) {
        *at = skip_space(*at);
        const ExpressionOperator *next = operator_at(*at);
        if (next == NULL || next->precedence < minimum) {
            return true;
        }
        *at += strlen(next->text);
        char after = **at;
        if ((next->operation == REM || next->operation == SIGNED_REM) && after >= '0' && after <= '9') {
            return false;
        }
        if (next->operation == REM && (after == '+' || after == '-' || after == '!')) {
            return false;
        }
        uint64_t right;
        if (!expression(at, next->precedence + 1, depth + 1, &right) || !calculate(next->operation, value, right)) {
            return false;
        }
    }
}

bool assembly_integer_expression(const char *text, uint64_t *value) {
    return generated_integer(text, value) || (expression(&text, 1, 0, value) && *text == '\0');
}

const char *assembly_integer_prefix(const char *text, uint64_t *value) {
    return expression(&text, 1, 0, value) ? text : NULL;
}
