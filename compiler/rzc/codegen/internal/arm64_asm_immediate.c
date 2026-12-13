#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <errno.h>
#include <stdlib.h>

bool arm64_asm_immediate(const char *text, uint64_t *value) {
    if (*text == '#') {
        text++;
    }
    char *end;
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 0);
    if (end == text || *end != '\0' || errno == ERANGE) {
        return false;
    }
    *value = parsed;
    return true;
}
#endif
