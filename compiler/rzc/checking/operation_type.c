#include "checking/checking.h"
#include "syntax/native_scalar.h"

#include "common/diagnostics.h"

ValueType promoted_type(ValueType type) {
#ifdef RAZUM_NATIVE_FRONTEND
    return (ValueType)rzc_scalar_promotion(CHECK_SCALAR_TYPES, type);
#else
    return is_integer(type) && type_info(type)->size < 4 ? TYPE_INT : type;
#endif
}

ValueType operation_type(const Expression *left, const Expression *right, int line, int column, const char *operator) {
#ifdef RAZUM_NATIVE_FRONTEND
    CheckScalarOperand lhs = scalar_operand(left);
    CheckScalarOperand rhs = scalar_operand(right);
    NativeBinaryTypeRequest req = {
        .op = 0,
        .left_type = lhs.type,
        .right_type = rhs.type,
        .left_literal_type = lhs.literal_type,
        .right_literal_type = rhs.literal_type,
        .left_val = lhs.integer,
        .right_val = rhs.integer,
        .left_is_int = lhs.is_integer ? 1 : 0,
        .right_is_int = rhs.is_integer ? 1 : 0,
        .left_from_const = lhs.from_constant ? 1 : 0,
        .right_from_const = rhs.from_constant ? 1 : 0,
        .left_too_large = lhs.too_large ? 1 : 0,
        .right_too_large = rhs.too_large ? 1 : 0,
    };
    int resolved = rzc_check_binary_type(&req);
    if (resolved >= 0) {
        return (ValueType)resolved;
    }
#else
    ValueType left_type = left->type;
    ValueType right_type = right->type;
    if (is_floating(left_type) || is_floating(right_type)) {
        return left_type == TYPE_DOUBLE || right_type == TYPE_DOUBLE ? TYPE_DOUBLE : TYPE_FLOAT;
    }
    left_type = promoted_type(left_type);
    right_type = promoted_type(right_type);
    if (literal_fits(left, right_type)) {
        left_type = right_type;
    } else if (literal_fits(right, left_type)) {
        right_type = left_type;
    }
    if (left_type == right_type) {
        return left_type;
    }
    const TypeInfo *left_info = type_info(left_type);
    const TypeInfo *right_info = type_info(right_type);
    if (left_info->is_signed == right_info->is_signed) {
        return left_info->size >= right_info->size ? left_type : right_type;
    }
    ValueType signed_type = left_info->is_signed ? left_type : right_type;
    ValueType unsigned_type = left_info->is_signed ? right_type : left_type;
    if (type_info(signed_type)->size > type_info(unsigned_type)->size) {
        return signed_type;
    }
    if (type_info(unsigned_type)->size != 8) {
        return TYPE_LONG;
    }
#endif
    compile_error(line, column, "'%s' mixes %s and %s; convert one side with (long) or (ulong)",
                  operator, type_with_article(left->type), type_with_article(right->type));
}
