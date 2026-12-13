#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_value(InternalProgram *program, const Expression *value, ValueType type) {
    if ((type == TYPE_POINTER || type == TYPE_STRING) && value->type == TYPE_ARRAY) {
        return internal_arm64_place(program, value);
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
