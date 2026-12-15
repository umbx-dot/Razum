#include "syntax/native_scalar.h"

#ifdef RAZUM_NATIVE_FRONTEND
_Static_assert(sizeof(CheckScalarType) == sizeof(TypeInfo), "checker scalar type size");
_Static_assert(offsetof(CheckScalarType, size) == offsetof(TypeInfo, size) &&
               offsetof(CheckScalarType, kind) == offsetof(TypeInfo, kind) &&
               offsetof(CheckScalarType, is_signed) == offsetof(TypeInfo, is_signed), "checker scalar type fields");
_Static_assert(TYPE_UNKNOWN == 0 && TYPE_BOOL == 2 && TYPE_CHAR == 3 && TYPE_INT == 8 && TYPE_LONG == 10 && TYPE_ULONG == 11 &&
               TYPE_FLOAT == 12 && TYPE_DOUBLE == 13 && KIND_INTEGER == 2 && KIND_FLOATING == 3, "checker scalar type tags");

CheckScalarOperand scalar_operand(const Expression *value) {
    CheckScalarOperand operand = {.type = value->type};
    if (value->kind == EXPRESSION_INT) {
        operand.is_integer = true;
        operand.integer = value->int_literal.value;
        operand.literal_type = value->int_literal.literal_type;
        operand.from_constant = value->int_literal.from_constant;
        operand.too_large = value->int_literal.too_large;
    } else {
        operand.is_real = value->kind == EXPRESSION_DOUBLE;
    }
    return operand;
}
#endif
