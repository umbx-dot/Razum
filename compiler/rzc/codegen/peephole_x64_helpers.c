#include "codegen/peephole_x64_internal.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
static const char *const REG32_NAMES[] = {
    "eax", "ebx", "ecx", "edx", "esi", "edi", "r8d", "r9d",
    "r10d", "r11d", "r12d", "r13d", "r14d", "r15d",
};
#endif

const char *peep_reg64_to_reg32(const char *reg, size_t len) {
#ifdef RAZUM_NATIVE_FRONTEND
    int32_t id = rzc_peep_reg64_id((uint8_t *)reg, (int32_t)len);
    return id >= 0 && id < 14 ? REG32_NAMES[id] : NULL;
#else
    static const struct { const char *r64; const char *r32; size_t len; } MAP[] = {
        {"rax", "eax", 3}, {"rbx", "ebx", 3}, {"rcx", "ecx", 3}, {"rdx", "edx", 3},
        {"rsi", "esi", 3}, {"rdi", "edi", 3}, {"r8", "r8d", 2}, {"r9", "r9d", 2},
        {"r10", "r10d", 3}, {"r11", "r11d", 3}, {"r12", "r12d", 3},
        {"r13", "r13d", 3}, {"r14", "r14d", 3}, {"r15", "r15d", 3},
    };
    for (size_t i = 0; i < sizeof MAP / sizeof MAP[0]; i++) {
        if (len == MAP[i].len && memcmp(reg, MAP[i].r64, len) == 0) {
            return MAP[i].r32;
        }
    }
    return NULL;
#endif
}

bool peep_is_xmm(const char *op, size_t len) {
#ifdef RAZUM_NATIVE_FRONTEND
    return rzc_peep_is_xmm((uint8_t *)op, (int32_t)len) != 0;
#else
    if (len == 4 && memcmp(op, "xmm", 3) == 0 && op[3] >= '0' && op[3] <= '9') {
        return true;
    }
    return len == 5 && memcmp(op, "xmm1", 4) == 0 && op[4] >= '0' && op[4] <= '5';
#endif
}

bool peep_is_stack_qword(const char *op, size_t len) {
    return len > 14 && memcmp(op, "qword [rsp + ", 13) == 0 && op[len - 1] == ']';
}

bool peep_is_mem_qword(const char *op, size_t len) {
    return len > 8 && memcmp(op, "qword [", 7) == 0 && op[len - 1] == ']';
}

bool peep_is_reg64_or_stack(const char *op, size_t len) {
    return peep_reg64_to_reg32(op, len) != NULL || peep_is_stack_qword(op, len);
}

bool peep_is_int_literal(const char *op, size_t len) {
#ifdef RAZUM_NATIVE_FRONTEND
    return rzc_peep_is_int_literal((uint8_t *)op, (int32_t)len) != 0;
#else
    if (len == 0) {
        return false;
    }
    size_t i = 0;
    if (op[0] == '-') {
        if (len == 1) {
            return false;
        }
        i = 1;
    }
    for (; i < len; i++) {
        if (op[i] < '0' || op[i] > '9') {
            return false;
        }
    }
    return true;
#endif
}

bool peep_split_two(const char *trim, size_t len, const char *op, const char **dst, size_t *dst_len, const char **src, size_t *src_len) {
    size_t olen = strlen(op);
    if (len < olen + 4 || memcmp(trim, op, olen) != 0 || trim[olen] != ' ') {
        return false;
    }
    const char *p = trim + olen + 1;
    const char *end = trim + len;
    const char *comma = memchr(p, ',', (size_t)(end - p));
    if (comma == NULL || comma + 2 > end || comma[1] != ' ') {
        return false;
    }
    *dst = p;
    *dst_len = (size_t)(comma - p);
    *src = comma + 2;
    *src_len = (size_t)(end - *src);
    return *dst_len > 0 && *src_len > 0;
}

int peep_next_code_line(const PeepLine *lines, int count, int start) {
    for (int i = start; i < count; i++) {
        if (lines[i].trim_len == 0 || lines[i].trim[0] == ';') {
            continue;
        }
        return i;
    }
    return -1;
}
