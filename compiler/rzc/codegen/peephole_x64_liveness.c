#include "codegen/peephole_x64_internal.h"

#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

static bool starts_word(const char *line, size_t len, const char *word) {
    size_t wlen = strlen(word);
    return len >= wlen && memcmp(line, word, wlen) == 0 &&
           (len == wlen || line[wlen] == ' ' || line[wlen] == '\t');
}

#ifndef RAZUM_NATIVE_FRONTEND
static bool preserves_flags(const char *line, size_t len) {
    static const char *const KEEP[] = {
        "mov", "lea", "push", "pop", "movsd", "vmovsd", "movzx", "movsx", "movsxd",
    };
    for (size_t i = 0; i < sizeof KEEP / sizeof KEEP[0]; i++) {
        if (starts_word(line, len, KEEP[i])) {
            return true;
        }
    }
    return false;
}

static bool overwrites_flags(const char *line, size_t len) {
    static const char *const CLOBBER[] = {
        "cmp", "test", "xor", "add", "sub", "and", "or", "imul", "call", "ret",
    };
    for (size_t i = 0; i < sizeof CLOBBER / sizeof CLOBBER[0]; i++) {
        if (starts_word(line, len, CLOBBER[i])) {
            return true;
        }
    }
    return false;
}
#endif

bool peep_flags_dead_after(const PeepLine *lines, int count, int start) {
    for (int i = start; i < count; i++) {
        if (lines[i].trim_len == 0 || lines[i].trim[0] == ';') {
            continue;
        }
        if (lines[i].len < 4 || memcmp(lines[i].start, "    ", 4) != 0) {
            return false;
        }
#ifdef RAZUM_NATIVE_FRONTEND
        int32_t eff = rzc_peep_flag_effect((uint8_t *)lines[i].trim, (int32_t)lines[i].trim_len);
        if (eff == 1) return true;
        if (eff == 2) continue;
        return false;
#else
        if (overwrites_flags(lines[i].trim, lines[i].trim_len)) {
            return true;
        }
        if (preserves_flags(lines[i].trim, lines[i].trim_len)) {
            continue;
        }
        return false;
#endif
    }
    return false;
}

bool peep_signed_or_eq_flag_user(const char *line, size_t len) {
#ifdef RAZUM_NATIVE_FRONTEND
    return rzc_peep_signed_flag_user((uint8_t *)line, (int32_t)len) != 0;
#else
    static const char *const USERS[] = {
        "je", "jne", "jz", "jnz", "jl", "jge", "jle", "jg",
        "sete", "setne", "setz", "setnz", "setl", "setge", "setle", "setg",
        "cmove", "cmovne", "cmovz", "cmovnz", "cmovl", "cmovge", "cmovle", "cmovg",
    };
    for (size_t i = 0; i < sizeof USERS / sizeof USERS[0]; i++) {
        if (starts_word(line, len, USERS[i])) {
            return true;
        }
    }
    return false;
#endif
}

bool peep_reg64_overwritten_next(const PeepLine *lines, int count, int next, const char *reg, size_t rlen) {
    int after = peep_next_code_line(lines, count, next + 1);
    if (after < 0 || lines[after].len < 4 || memcmp(lines[after].start, "    ", 4) != 0) {
        return false;
    }
    const char *adst = NULL, *asrc = NULL;
    size_t adl = 0, asl = 0;
    if (peep_split_two(lines[after].trim, lines[after].trim_len, "mov", &adst, &adl, &asrc, &asl) &&
        adl == rlen && memcmp(adst, reg, rlen) == 0 &&
        (peep_is_reg64_or_stack(asrc, asl) || peep_is_int_literal(asrc, asl)) &&
        !(asl == rlen && memcmp(asrc, reg, rlen) == 0)) {
        return true;
    }
    const char *r32 = peep_reg64_to_reg32(reg, rlen);
    if (r32 != NULL && peep_split_two(lines[after].trim, lines[after].trim_len, "xor", &adst, &adl, &asrc, &asl)) {
        size_t r32len = strlen(r32);
        if (adl == r32len && asl == r32len && memcmp(adst, r32, r32len) == 0 && memcmp(asrc, r32, r32len) == 0) {
            return true;
        }
    }
    if (peep_split_two(lines[after].trim, lines[after].trim_len, "lea", &adst, &adl, &asrc, &asl) &&
        adl == rlen && memcmp(adst, reg, rlen) == 0 &&
        asl > 7 && memcmp(asrc, "[rsp + ", 7) == 0 && asrc[asl - 1] == ']') {
        return true;
    }
    return false;
}

static bool line_mentions_xmm(const char *line, size_t len) {
    for (size_t i = 0; i + 3 <= len; i++) {
        if (memcmp(line + i, "xmm", 3) == 0 || memcmp(line + i, "ymm", 3) == 0) {
            return true;
        }
    }
    return false;
}

bool peep_xmm_dead_after(const PeepLine *lines, int count, int start, const char *xmm, size_t xlen) {
    int checked = 0;
    for (int i = start; i < count && checked < 4; i++) {
        if (lines[i].trim_len == 0 || lines[i].trim[0] == ';') {
            continue;
        }
        if (lines[i].len < 4 || memcmp(lines[i].start, "    ", 4) != 0) {
            return false;
        }
        const char *t = lines[i].trim;
        size_t tl = lines[i].trim_len;
        const char *adst = NULL, *asrc = NULL;
        size_t adl = 0, asl = 0;
        if (peep_split_two(t, tl, "movsd", &adst, &adl, &asrc, &asl) &&
            adl == xlen && memcmp(adst, xmm, xlen) == 0 &&
            !(asl == xlen && memcmp(asrc, xmm, xlen) == 0)) {
            return true;
        }
        if (peep_split_two(t, tl, "cvtsi2sd", &adst, &adl, &asrc, &asl) &&
            adl == xlen && memcmp(adst, xmm, xlen) == 0) {
            return true;
        }
        if ((peep_split_two(t, tl, "xorpd", &adst, &adl, &asrc, &asl) ||
             peep_split_two(t, tl, "pxor", &adst, &adl, &asrc, &asl)) &&
            adl == xlen && asl == xlen && memcmp(adst, xmm, xlen) == 0 && memcmp(asrc, xmm, xlen) == 0) {
            return true;
        }
        if (!line_mentions_xmm(t, tl) &&
            (starts_word(t, tl, "lea") || starts_word(t, tl, "mov") || starts_word(t, tl, "add") ||
             starts_word(t, tl, "sub") || starts_word(t, tl, "xor") || starts_word(t, tl, "cmp") ||
             starts_word(t, tl, "test") || starts_word(t, tl, "imul") || starts_word(t, tl, "movzx") ||
             starts_word(t, tl, "movsx") || starts_word(t, tl, "movsxd"))) {
            checked++;
            continue;
        }
        return false;
    }
    return false;
}
