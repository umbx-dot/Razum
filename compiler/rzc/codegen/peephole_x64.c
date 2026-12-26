#include "codegen/codegen.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static const char *reg64_to_reg32(const char *reg, size_t len) {
    if (len == 3) {
        if (memcmp(reg, "rax", 3) == 0) return "eax";
        if (memcmp(reg, "rbx", 3) == 0) return "ebx";
        if (memcmp(reg, "rcx", 3) == 0) return "ecx";
        if (memcmp(reg, "rdx", 3) == 0) return "edx";
        if (memcmp(reg, "rsi", 3) == 0) return "esi";
        if (memcmp(reg, "rdi", 3) == 0) return "edi";
        if (memcmp(reg, "r10", 3) == 0) return "r10d";
        if (memcmp(reg, "r11", 3) == 0) return "r11d";
        if (memcmp(reg, "r12", 3) == 0) return "r12d";
        if (memcmp(reg, "r13", 3) == 0) return "r13d";
        if (memcmp(reg, "r14", 3) == 0) return "r14d";
        if (memcmp(reg, "r15", 3) == 0) return "r15d";
    } else if (len == 2) {
        if (memcmp(reg, "r8", 2) == 0) return "r8d";
        if (memcmp(reg, "r9", 2) == 0) return "r9d";
    }
    return NULL;
}

static bool is_reg64_or_stack(const char *op, size_t len) {
    if (reg64_to_reg32(op, len) != NULL) {
        return true;
    }
    return len > 12 && memcmp(op, "qword [rsp + ", 13) == 0 && op[len - 1] == ']';
}

static bool starts_word(const char *line, size_t len, const char *word) {
    size_t wlen = strlen(word);
    return len >= wlen && memcmp(line, word, wlen) == 0 &&
           (len == wlen || line[wlen] == ' ' || line[wlen] == '\t');
}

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

typedef struct {
    const char *start;
    size_t len;
    const char *trim;
    size_t trim_len;
} LineSpan;

static bool flags_dead_after(const LineSpan *lines, int count, int start) {
    for (int i = start; i < count; i++) {
        if (lines[i].trim_len == 0 || lines[i].trim[0] == ';') {
            continue;
        }
        if (lines[i].len < 4 || memcmp(lines[i].start, "    ", 4) != 0) {
            return false;
        }
        if (overwrites_flags(lines[i].trim, lines[i].trim_len)) {
            return true;
        }
        if (preserves_flags(lines[i].trim, lines[i].trim_len)) {
            continue;
        }
        return false;
    }
    return false;
}

static bool signed_or_eq_flag_user(const char *line, size_t len) {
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
}

static bool split_mov(const char *trim, size_t len, const char **dst, size_t *dst_len, const char **src, size_t *src_len) {
    if (len < 7 || memcmp(trim, "mov ", 4) != 0) {
        return false;
    }
    const char *p = trim + 4;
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

static int next_code_line(const LineSpan *lines, int count, int start) {
    for (int i = start; i < count; i++) {
        if (lines[i].trim_len == 0 || lines[i].trim[0] == ';') {
            continue;
        }
        return i;
    }
    return -1;
}

void peephole_x64_assembly(TextBuffer *input) {
    if (input == NULL || input->data == NULL || input->length == 0) {
        return;
    }
    int cap = 1024;
    int count = 0;
    LineSpan *lines = malloc((size_t)cap * sizeof *lines);
    if (lines == NULL) {
        return;
    }
    const char *text = input->data;
    size_t pos = 0;
    while (pos < input->length) {
        size_t s = pos;
        while (pos < input->length && text[pos] != '\n') {
            pos++;
        }
        size_t e = pos;
        if (pos < input->length && text[pos] == '\n') {
            pos++;
        }
        size_t ts = s;
        while (ts < e && (text[ts] == ' ' || text[ts] == '\t')) {
            ts++;
        }
        size_t te = e;
        while (te > ts && (text[te - 1] == ' ' || text[te - 1] == '\t' || text[te - 1] == '\r')) {
            te--;
        }
        if (count == cap) {
            cap *= 2;
            LineSpan *grown = realloc(lines, (size_t)cap * sizeof *grown);
            if (grown == NULL) {
                free(lines);
                return;
            }
            lines = grown;
        }
        lines[count++] = (LineSpan){text + s, e - s, text + ts, te - ts};
    }

    TextBuffer out = {0};
    for (int i = 0; i < count; i++) {
        const char *t = lines[i].trim;
        size_t tl = lines[i].trim_len;
        bool indented = lines[i].len >= 4 && memcmp(lines[i].start, "    ", 4) == 0;
        if (indented) {
            const char *dst = NULL, *src = NULL;
            size_t dl = 0, sl = 0;
            if (split_mov(t, tl, &dst, &dl, &src, &sl)) {
                if (dl == sl && memcmp(dst, src, dl) == 0 && reg64_to_reg32(dst, dl) != NULL) {
                    continue;
                }
                if (sl == 1 && src[0] == '0') {
                    const char *r32 = reg64_to_reg32(dst, dl);
                    if (r32 != NULL && flags_dead_after(lines, count, i + 1)) {
                        text_line(&out, "    xor %s, %s", r32, r32);
                        continue;
                    }
                }
                int next = next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].len >= 4 && memcmp(lines[next].start, "    ", 4) == 0) {
                    const char *ndst = NULL, *nsrc = NULL;
                    size_t ndl = 0, nsl = 0;
                    if (split_mov(lines[next].trim, lines[next].trim_len, &ndst, &ndl, &nsrc, &nsl)) {
                        if (ndl == sl && nsl == dl && memcmp(ndst, src, sl) == 0 && memcmp(nsrc, dst, dl) == 0 &&
                            is_reg64_or_stack(dst, dl) && is_reg64_or_stack(src, sl)) {
                            text_append_bytes(&out, lines[i].start, lines[i].len);
                            text_append(&out, "\n");
                            for (int k = i + 1; k < next; k++) {
                                text_append_bytes(&out, lines[k].start, lines[k].len);
                                text_append(&out, "\n");
                            }
                            i = next;
                            continue;
                        }
                        if (reg64_to_reg32(dst, dl) != NULL && reg64_to_reg32(src, sl) != NULL &&
                            reg64_to_reg32(ndst, ndl) != NULL &&
                            nsl == dl && memcmp(nsrc, dst, dl) == 0 &&
                            !(ndl == dl && memcmp(ndst, dst, dl) == 0)) {
                            int after = next_code_line(lines, count, next + 1);
                            if (after >= 0 && lines[after].len >= 4 && memcmp(lines[after].start, "    ", 4) == 0) {
                                const char *adst = NULL, *asrc = NULL;
                                size_t adl = 0, asl = 0;
                                if (split_mov(lines[after].trim, lines[after].trim_len, &adst, &adl, &asrc, &asl) &&
                                    adl == dl && memcmp(adst, dst, dl) == 0 &&
                                    is_reg64_or_stack(asrc, asl) &&
                                    !(asl == dl && memcmp(asrc, dst, dl) == 0)) {
                                    if (!(ndl == sl && memcmp(ndst, src, sl) == 0)) {
                                        text_line(&out, "    mov %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                                    }
                                    i = next;
                                    continue;
                                }
                            }
                        }
                    }
                }
            }
            if (tl >= 7 && memcmp(t, "cmp ", 4) == 0 && tl > 3 && memcmp(t + tl - 3, ", 0", 3) == 0) {
                const char *reg = t + 4;
                size_t rlen = tl - 7;
                int next = next_code_line(lines, count, i + 1);
                if (reg64_to_reg32(reg, rlen) != NULL && next >= 0 &&
                    signed_or_eq_flag_user(lines[next].trim, lines[next].trim_len)) {
                    text_line(&out, "    test %.*s, %.*s", (int)rlen, reg, (int)rlen, reg);
                    continue;
                }
            }
            if (tl > 4 && memcmp(t, "jmp ", 4) == 0) {
                int next = next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].trim_len == (tl - 4) + 1 &&
                    lines[next].trim[lines[next].trim_len - 1] == ':' &&
                    memcmp(lines[next].trim, t + 4, tl - 4) == 0) {
                    continue;
                }
            }
        }
        text_append_bytes(&out, lines[i].start, lines[i].len);
        text_append(&out, "\n");
    }

    free(lines);
    free(input->data);
    *input = out;
}
