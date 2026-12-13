#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_scalar(ValueType type) {
    return type == TYPE_BOOL || type == TYPE_POINTER || is_integer(type);
}
#endif
