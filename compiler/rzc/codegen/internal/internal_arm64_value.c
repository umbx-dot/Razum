#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_value(InternalProgram *program, const Expression *value, ValueType type) {
    if (is_floating(type)) {
        if (!internal_arm64_double(program, value)) {
            return false;
        }
        if (type == TYPE_FLOAT) {
            internal_arm64_float_unary(program, ARM64_FLOAT_NARROW, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
        }
        return true;
    }
    if (is_floating(value->type)) {
        return (is_integer(type) || type == TYPE_BOOL) && internal_arm64_float_integer(program, value, type);
    }
    if ((type == TYPE_POINTER || type == TYPE_STRING) && value->type == TYPE_ARRAY) {
        return managed_array(value->shape) ? internal_arm64_array(program, value) : internal_arm64_place(program, value);
    }
    if (!internal_arm64_scalar(type) || !internal_arm64_expression(program, value)) {
        return false;
    }
    if (value->type != type && !widens(value->type, type)) {
        internal_arm64_narrow(program, type);
    }
    return true;
}
#endif
