#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

static bool ascii_space(unsigned char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == '\v' || byte == '\f';
}

InternalFlow internal_riscv64_asm(InternalProgram *program, const char *assembly) {
    if (assembly == NULL) {
        return INTERNAL_UNSUPPORTED;
    }
    const char *start = assembly;
    while (ascii_space((unsigned char)*start)) {
        start++;
    }
    const char *end = start + strlen(start);
    while (end > start && ascii_space((unsigned char)end[-1])) {
        end--;
    }
    if ((size_t)(end - start) == 3 && memcmp(start, "ud2", 3) == 0) {
        internal_instruction(program, ENCODER_TRAP, 0, 0);
        return INTERNAL_CONTINUES;
    }
    return INTERNAL_UNSUPPORTED;
}
#endif
