#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

Arm64FloatUnary internal_arm64_math_unary(const Function *function) {
    static const char MATH_REAL[] = "<rzc>/libraries/math/real/";
    if (!function->is_library || strncmp(function->source_path, MATH_REAL, sizeof MATH_REAL - 1) != 0) {
        return ARM64_FLOAT_UNRECOGNIZED;
    }
    const char *path = function->source_path + sizeof MATH_REAL - 1;
    if (strcmp(path, "sqrt.rz") == 0) {
        return ARM64_FLOAT_SQRT;
    }
    if (strcmp(path, "floor/native-arm64/floor.rz") == 0) {
        return ARM64_FLOAT_FLOOR;
    }
    if (strcmp(path, "ceil.rz") == 0) {
        return ARM64_FLOAT_CEIL;
    }
    if (strcmp(path, "trunc.rz") == 0) {
        return ARM64_FLOAT_TRUNCATE;
    }
    return ARM64_FLOAT_UNRECOGNIZED;
}
#endif
