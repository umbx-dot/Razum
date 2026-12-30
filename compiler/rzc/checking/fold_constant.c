#include "checking/checking.h"

#include <stdint.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static int64_t wrap(int64_t value, ValueType type) {
#ifdef RAZUM_NATIVE_FRONTEND
    const TypeInfo *info = type_info(type);
    return rzc_wrap_int(value, (int32_t)info->size, info->is_signed ? 1 : 0, type == TYPE_BOOL ? 1 : 0);
#else
    if (type == TYPE_BOOL) {
        return value != 0;
    }
    const TypeInfo *info = type_info(type);
    if (info->size == 8) {
        return value;
    }
    int bits = 8 * info->size;
    uint64_t mask = ((uint64_t)1 << bits) - 1;
    uint64_t low = (uint64_t)value & mask;
    if (info->is_signed && (low >> (bits - 1)) != 0) {
        return (int64_t)(low | ~mask);
    }
    return (int64_t)low;
#endif
}

static Expression *make_int(const Expression *origin, int64_t value, ValueType type) {
    Expression *result = new_expression(EXPRESSION_INT, origin->line, origin->column);
    result->int_literal.value = wrap(value, type);
    result->int_literal.literal_type = type;
    result->int_literal.too_large = type == TYPE_ULONG && result->int_literal.value < 0;
    result->type = type;
    return result;
}

static Expression *make_double(const Expression *origin, double value, ValueType type) {
    Expression *result = new_expression(EXPRESSION_DOUBLE, origin->line, origin->column);
    result->double_literal = type == TYPE_FLOAT ? (double)(float)value : value;
    result->type = TYPE_DOUBLE;
    return result;
}

static double as_double(const Expression *value) {
    if (value->kind == EXPRESSION_DOUBLE) {
        return value->double_literal;
    }
    bool is_unsigned = is_integer(value->type) && !type_info(value->type)->is_signed;
    return is_unsigned ? (double)(uint64_t)value->int_literal.value : (double)value->int_literal.value;
}

static const double TWO_TO_63 = 9223372036854775808.0;

static int64_t as_integer(const Expression *value) {
    if (value->kind != EXPRESSION_DOUBLE) {
        return value->int_literal.value;
    }
    double number = value->double_literal;
    return number >= -TWO_TO_63 && number < TWO_TO_63 ? (int64_t)number : INT64_MIN;
}

static int64_t as_unsigned_long(const Expression *value) {
    double number = value->kind == EXPRESSION_DOUBLE ? value->double_literal : 0.0;
    if (value->kind != EXPRESSION_DOUBLE || number < TWO_TO_63) {
        return as_integer(value);
    }
    return number < 2.0 * TWO_TO_63 ? (int64_t)(uint64_t)number : 0;
}

static Expression *convert(const Expression *origin, const Expression *value, ValueType type, TargetCPU cpu) {
    if (is_floating(type)) {
        return make_double(origin, as_double(value), type);
    }
    if (type == TYPE_ULONG) {
        if (cpu == TARGET_CPU_RISCV64 && value->kind == EXPRESSION_DOUBLE && value->double_literal != value->double_literal) {
            return make_int(origin, INT64_MIN, type);
        }
        return make_int(origin, as_unsigned_long(value), type);
    }
    if (type == TYPE_BOOL || is_integer(type)) {
        return make_int(origin, as_integer(value), type);
    }
    return NULL;
}

static Expression *fold_floating(const Expression *expression, const Expression *left, const Expression *right,
                                 TargetCPU cpu) {
    double a = as_double(left);
    double b = as_double(right);
    double result;
    switch (expression->binary.operator) {
        case OP_ADD: result = a + b; break;
        case OP_SUBTRACT: result = a - b; break;
        case OP_MULTIPLY: result = a * b; break;
        case OP_DIVIDE: result = a / b; break;
        case OP_EQUAL: return make_int(expression, a == b, TYPE_BOOL);
        case OP_NOT_EQUAL: return make_int(expression, a != b, TYPE_BOOL);
        case OP_LESS: return make_int(expression, a < b, TYPE_BOOL);
        case OP_LESS_EQUAL: return make_int(expression, a <= b, TYPE_BOOL);
        case OP_GREATER: return make_int(expression, a > b, TYPE_BOOL);
        case OP_GREATER_EQUAL: return make_int(expression, a >= b, TYPE_BOOL);
        default: return NULL;
    }
    if (result != result) {
        if (cpu == TARGET_CPU_RISCV64) {
            uint64_t bits = UINT64_C(0x7ff8000000000000);
            memcpy(&result, &bits, sizeof result);
        } else if (a != a) {
            result = a;
        } else if (b != b) {
            result = b;
        } else {
            uint64_t bits = cpu == TARGET_CPU_ARM64 ? UINT64_C(0x7ff8000000000000) : UINT64_C(0xfff8000000000000);
            memcpy(&result, &bits, sizeof result);
        }
    }
    return make_double(expression, result, TYPE_DOUBLE);
}

static Expression *fold_integer(const Expression *expression, const Expression *left, const Expression *right,
                               bool required) {
    ValueType operation = expression->binary.operation;
#ifdef RAZUM_NATIVE_FRONTEND
    const TypeInfo *info = type_info(operation);
    NativeConstFoldRequest req = {
        .op = (int32_t)expression->binary.operator,
        .value_type = (int32_t)operation,
        .is_unary = 0,
        .lhs = left->int_literal.value,
        .rhs = right->int_literal.value,
        .size = (int32_t)info->size,
        .is_signed = (operation == TYPE_BOOL || info->is_signed) ? 1 : 0,
        .is_bool = operation == TYPE_BOOL ? 1 : 0,
    };
    int32_t status = rzc_check_fold_int(&req);
    if (status < 0 || req.out_div_zero != 0) {
        if (required) {
            compile_error(right->line, right->column, "a constant divides by zero");
        }
        return NULL;
    }
    if (status == 0) {
        return NULL;
    }
    return make_int(expression, req.out_value, req.out_is_bool != 0 ? TYPE_BOOL : operation);
#else
    bool is_signed = operation == TYPE_BOOL || type_info(operation)->is_signed;
    int64_t a = wrap(left->int_literal.value, operation);
    int64_t b = wrap(right->int_literal.value, operation);
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    Operator operator = expression->binary.operator;
    if ((operator == OP_DIVIDE || operator == OP_REMAINDER) && b == 0) {
        if (required) {
            compile_error(right->line, right->column, "a constant divides by zero");
        }
        return NULL;
    }
    int shift = (int)(ub & (operation != TYPE_BOOL && type_info(operation)->size == 8 ? 63 : 31));
    switch (operator) {
        case OP_ADD: return make_int(expression, (int64_t)(ua + ub), operation);
        case OP_SUBTRACT: return make_int(expression, (int64_t)(ua - ub), operation);
        case OP_MULTIPLY: return make_int(expression, (int64_t)(ua * ub), operation);
        case OP_DIVIDE: return make_int(expression, is_signed ? (b == -1 ? (int64_t)(0 - ua) : a / b) : (int64_t)(ua / ub), operation);
        case OP_REMAINDER: return make_int(expression, is_signed ? (b == -1 ? 0 : a % b) : (int64_t)(ua % ub), operation);
        case OP_BIT_AND: return make_int(expression, a & b, operation);
        case OP_BIT_OR: return make_int(expression, a | b, operation);
        case OP_BIT_XOR: return make_int(expression, a ^ b, operation);
        case OP_SHIFT_LEFT: return make_int(expression, (int64_t)(ua << shift), operation);
        case OP_SHIFT_RIGHT: return make_int(expression, is_signed ? a >> shift : (int64_t)(ua >> shift), operation);
        case OP_EQUAL: return make_int(expression, a == b, TYPE_BOOL);
        case OP_NOT_EQUAL: return make_int(expression, a != b, TYPE_BOOL);
        case OP_LESS: return make_int(expression, is_signed ? a < b : ua < ub, TYPE_BOOL);
        case OP_LESS_EQUAL: return make_int(expression, is_signed ? a <= b : ua <= ub, TYPE_BOOL);
        case OP_GREATER: return make_int(expression, is_signed ? a > b : ua > ub, TYPE_BOOL);
        case OP_GREATER_EQUAL: return make_int(expression, is_signed ? a >= b : ua >= ub, TYPE_BOOL);
        default: return NULL;
    }
#endif
}

static bool is_number_literal(const Expression *value) {
    return value != NULL && value->kind != EXPRESSION_STRING;
}

static Expression *fold_value(const Expression *expression, bool required, TargetCPU cpu);

static Expression *fold_logical(const Expression *expression, bool required, TargetCPU cpu) {
    Expression *left = fold_value(expression->binary.left, required, cpu);
    if (!is_number_literal(left)) {
        return NULL;
    }
    bool a = as_integer(left) != 0;
    if (expression->binary.operator == OP_AND ? !a : a) {
        return make_int(expression, a, TYPE_BOOL);
    }
    Expression *right = fold_value(expression->binary.right, required, cpu);
    return is_number_literal(right) ? make_int(expression, as_integer(right) != 0, TYPE_BOOL) : NULL;
}

static Expression *fold_binary(const Expression *expression, bool required, TargetCPU cpu) {
    Operator operator = expression->binary.operator;
    if (operator == OP_AND || operator == OP_OR) {
        return fold_logical(expression, required, cpu);
    }
    if (!required && is_floating(expression->binary.operation)) {
        return NULL;
    }
    Expression *left = fold_value(expression->binary.left, required, cpu);
    if (!required && !is_number_literal(left)) {
        return NULL;
    }
    Expression *right = fold_value(expression->binary.right, required, cpu);
    if (!is_number_literal(left) || !is_number_literal(right)) {
        return NULL;
    }
    if (is_floating(expression->binary.operation)) {
        return fold_floating(expression, left, right, cpu);
    }
    return fold_integer(expression, left, right, required);
}

static Expression *fold_unary(const Expression *expression, bool required, TargetCPU cpu) {
    Expression *operand = fold_value(expression->unary.operand, required, cpu);
    if (!is_number_literal(operand)) {
        return NULL;
    }
    switch (expression->unary.operator) {
        case OP_NOT: return make_int(expression, as_integer(operand) == 0, TYPE_BOOL);
        case OP_BIT_NOT: return make_int(expression, ~operand->int_literal.value, expression->type);
        default:
            if (operand->kind == EXPRESSION_DOUBLE) {
                return make_double(expression, -operand->double_literal, TYPE_DOUBLE);
            }
            return make_int(expression, (int64_t)(0 - (uint64_t)operand->int_literal.value), expression->type);
    }
}

static Expression *fold_conditional(const Expression *expression, bool required, TargetCPU cpu) {
    Expression *condition = fold_value(expression->conditional.condition, required, cpu);
    if (!is_number_literal(condition)) {
        return NULL;
    }
    const Expression *chosen = as_integer(condition) != 0 ? expression->conditional.when_true : expression->conditional.when_false;
    Expression *value = fold_value(chosen, required, cpu);
    if (!is_number_literal(value)) {
        return value;
    }
    return convert(expression, value, expression->type, cpu);
}

static Expression *fold_value(const Expression *expression, bool required, TargetCPU cpu) {
    if (!required && expression->type != TYPE_BOOL && !is_integer(expression->type)) {
        return NULL;
    }
    switch (expression->kind) {
        case EXPRESSION_INT:
        case EXPRESSION_DOUBLE:
        case EXPRESSION_STRING: {
            Expression *copy = arena_alloc(sizeof *copy);
            *copy = *expression;
            return copy;
        }
        case EXPRESSION_UNARY:
            return fold_unary(expression, required, cpu);
        case EXPRESSION_BINARY:
            return fold_binary(expression, required, cpu);
        case EXPRESSION_CAST: {
            Expression *operand = fold_value(expression->cast.operand, required, cpu);
            return is_number_literal(operand) ? convert(expression, operand, expression->cast.target, cpu) : NULL;
        }
        case EXPRESSION_CONDITIONAL:
            return fold_conditional(expression, required, cpu);
        case EXPRESSION_FIELD:
            if (!required && expression->field.is_length && expression->field.base->shape->count >= 0) {
                return make_int(expression, expression->field.base->shape->count, TYPE_INT);
            }
            return NULL;
        default:
            return NULL;
    }
}

Expression *fold_constant(const Expression *expression, TargetCPU cpu) {
    return fold_value(expression, true, cpu);
}

const Expression *try_fold_integer(const Expression *expression) {
    return fold_value(expression, false, TARGET_CPU_X64);
}
