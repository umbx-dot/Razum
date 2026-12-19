#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

bool riscv64_asm_immediate(const char *text, int64_t *value, uint64_t *bits, bool *negative) {
    if (*text == '#') {
        text++;
    }
    bool is_negative = false;
    if (*text == '-') {
        is_negative = true;
        text++;
    }
    if (*text == '\0' || *text == '+') {
        return false;
    }
    char *end;
    errno = 0;
    unsigned long long parsed = strtoull(text, &end, 0);
    if (end == text || *end != '\0' || errno == ERANGE) {
        return false;
    }
    uint64_t result_bits = (uint64_t)parsed;
    if (is_negative) {
        if (result_bits > (uint64_t)INT64_MAX + UINT64_C(1)) {
            return false;
        }
        result_bits = UINT64_C(0) - result_bits;
    }
    if (bits != NULL) {
        *bits = result_bits;
    }
    if (value != NULL) {
        *value = (int64_t)result_bits;
    }
    if (negative != NULL) {
        *negative = is_negative;
    }
    return true;
}
#endif
