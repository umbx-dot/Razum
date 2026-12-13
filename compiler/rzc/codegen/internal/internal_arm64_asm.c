#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <ctype.h>
#include <string.h>

InternalFlow internal_arm64_asm(InternalProgram *program, const char *assembly) {
    while (isspace((unsigned char)*assembly)) {
        assembly++;
    }
    if (strncmp(assembly, "ud2", 3) != 0) {
        return INTERNAL_UNSUPPORTED;
    }
    assembly += 3;
    while (isspace((unsigned char)*assembly)) {
        assembly++;
    }
    if (*assembly != '\0') {
        return INTERNAL_UNSUPPORTED;
    }
    internal_instruction(program, ENCODER_ARM64_BOUNDS_FAULT, 0, 0);
    return INTERNAL_RETURNS;
}
#endif
