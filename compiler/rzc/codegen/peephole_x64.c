#include "codegen/codegen.h"
#include "codegen/peephole_x64_internal.h"

#include <stdlib.h>
#include <string.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"

void peephole_x64_assembly(TextBuffer *input) {
    if (input == NULL || input->data == NULL || input->length == 0) {
        return;
    }
    int32_t line_cap = 2;
    for (size_t i = 0; i < input->length; i++) {
        if (input->data[i] == '\n') {
            line_cap++;
        }
    }
    NativePeepLine *lines = malloc((size_t)line_cap * sizeof *lines);
    if (lines == NULL) {
        return;
    }
    size_t out_cap = input->length + (size_t)line_cap * 4 + 256;
    char *out = malloc(out_cap);
    if (out == NULL) {
        free(lines);
        return;
    }
    int64_t written = rzc_peephole_x64((uint8_t *)input->data, (int64_t)input->length, lines, line_cap, (uint8_t *)out, (int64_t)out_cap);
    if (written >= (int64_t)out_cap) {
        out_cap = (size_t)written + 1;
        char *grown = realloc(out, out_cap);
        if (grown == NULL) {
            free(out);
            free(lines);
            return;
        }
        out = grown;
        written = rzc_peephole_x64((uint8_t *)input->data, (int64_t)input->length, lines, line_cap, (uint8_t *)out, (int64_t)out_cap);
    }
    free(lines);
    if (written < 0) {
        free(out);
        return;
    }
    free(input->data);
    input->data = out;
    input->length = (size_t)written;
    input->capacity = out_cap;
}
#else

static PeepLine *split_lines(const TextBuffer *input, int *out_count) {
    int cap = 1024;
    int count = 0;
    PeepLine *lines = malloc((size_t)cap * sizeof *lines);
    if (lines == NULL) {
        return NULL;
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
            PeepLine *grown = realloc(lines, (size_t)cap * sizeof *grown);
            if (grown == NULL) {
                free(lines);
                return NULL;
            }
            lines = grown;
        }
        lines[count++] = (PeepLine){text + s, e - s, text + ts, te - ts};
    }
    *out_count = count;
    return lines;
}

static void emit_between(TextBuffer *out, const PeepLine *lines, int from, int to) {
    for (int k = from; k < to; k++) {
        text_append_bytes(out, lines[k].start, lines[k].len);
        text_append(out, "\n");
    }
}

void peephole_x64_assembly(TextBuffer *input) {
    if (input == NULL || input->data == NULL || input->length == 0) return;
    int count = 0;
    PeepLine *lines = split_lines(input, &count);
    if (lines == NULL) return;
    TextBuffer out = {0};
    for (int i = 0; i < count; i++) {
        const char *t = lines[i].trim;
        size_t tl = lines[i].trim_len;
        bool indented = lines[i].len >= 4 && memcmp(lines[i].start, "    ", 4) == 0;
        if (indented) {
            const char *dst = NULL, *src = NULL;
            size_t dl = 0, sl = 0;
            if (peep_split_two(t, tl, "mov", &dst, &dl, &src, &sl)) {
                if (dl == sl && memcmp(dst, src, dl) == 0 && peep_reg64_to_reg32(dst, dl) != NULL) {
                    continue;
                }
                if (sl == 1 && src[0] == '0') {
                    const char *r32 = peep_reg64_to_reg32(dst, dl);
                    if (r32 != NULL && peep_flags_dead_after(lines, count, i + 1)) {
                        text_line(&out, "    xor %s, %s", r32, r32);
                        continue;
                    }
                }
                int next = peep_next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].len >= 4 && memcmp(lines[next].start, "    ", 4) == 0) {
                    const char *ndst = NULL, *nsrc = NULL;
                    size_t ndl = 0, nsl = 0;
                    if (peep_split_two(lines[next].trim, lines[next].trim_len, "mov", &ndst, &ndl, &nsrc, &nsl)) {
                        if (ndl == sl && nsl == dl && memcmp(ndst, src, sl) == 0 && memcmp(nsrc, dst, dl) == 0 &&
                            peep_is_reg64_or_stack(dst, dl) && peep_is_reg64_or_stack(src, sl)) {
                            text_append_bytes(&out, lines[i].start, lines[i].len);
                            text_append(&out, "\n");
                            emit_between(&out, lines, i + 1, next);
                            i = next;
                            continue;
                        }
                        if (peep_is_stack_qword(dst, dl) && peep_reg64_to_reg32(src, sl) != NULL &&
                            peep_reg64_to_reg32(ndst, ndl) != NULL &&
                            nsl == dl && memcmp(nsrc, dst, dl) == 0) {
                            text_append_bytes(&out, lines[i].start, lines[i].len);
                            text_append(&out, "\n");
                            emit_between(&out, lines, i + 1, next);
                            text_line(&out, "    mov %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                            i = next;
                            continue;
                        }
                        if (peep_reg64_to_reg32(dst, dl) != NULL &&
                            (peep_is_reg64_or_stack(src, sl) || peep_is_int_literal(src, sl)) &&
                            peep_reg64_to_reg32(ndst, ndl) != NULL &&
                            nsl == dl && memcmp(nsrc, dst, dl) == 0 &&
                            !(ndl == dl && memcmp(ndst, dst, dl) == 0) &&
                            peep_reg64_overwritten_next(lines, count, next, dst, dl)) {
                            if (sl == 1 && src[0] == '0' && peep_flags_dead_after(lines, count, next + 1)) {
                                const char *nr32 = peep_reg64_to_reg32(ndst, ndl);
                                text_line(&out, "    xor %s, %s", nr32, nr32);
                            } else if (!(ndl == sl && memcmp(ndst, src, sl) == 0)) {
                                text_line(&out, "    mov %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                            }
                            i = next;
                            continue;
                        }
                    }
                }
            }
            if (peep_split_two(t, tl, "lea", &dst, &dl, &src, &sl) && peep_reg64_to_reg32(dst, dl) != NULL) {
                int next = peep_next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].len >= 4 && memcmp(lines[next].start, "    ", 4) == 0) {
                    const char *ndst = NULL, *nsrc = NULL;
                    size_t ndl = 0, nsl = 0;
                    if (peep_split_two(lines[next].trim, lines[next].trim_len, "mov", &ndst, &ndl, &nsrc, &nsl) &&
                        peep_reg64_to_reg32(ndst, ndl) != NULL &&
                        nsl == dl && memcmp(nsrc, dst, dl) == 0 &&
                        !(ndl == dl && memcmp(ndst, dst, dl) == 0) &&
                        peep_reg64_overwritten_next(lines, count, next, dst, dl)) {
                        text_line(&out, "    lea %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                        i = next;
                        continue;
                    }
                }
            }
            if (peep_split_two(t, tl, "movsd", &dst, &dl, &src, &sl)) {
                if (dl == sl && memcmp(dst, src, dl) == 0 && peep_is_xmm(dst, dl)) {
                    continue;
                }
                int next = peep_next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].len >= 4 && memcmp(lines[next].start, "    ", 4) == 0) {
                    const char *ndst = NULL, *nsrc = NULL;
                    size_t ndl = 0, nsl = 0;
                    if (peep_split_two(lines[next].trim, lines[next].trim_len, "movsd", &ndst, &ndl, &nsrc, &nsl) &&
                        peep_is_xmm(dst, dl) && nsl == dl && memcmp(nsrc, dst, dl) == 0 &&
                        !(ndl == dl && memcmp(ndst, dst, dl) == 0) &&
                        ((peep_is_xmm(ndst, ndl) && (peep_is_xmm(src, sl) || peep_is_mem_qword(src, sl))) ||
                         (peep_is_mem_qword(ndst, ndl) && peep_is_xmm(src, sl))) &&
                        peep_xmm_dead_after(lines, count, next + 1, dst, dl)) {
                        if (!(ndl == sl && memcmp(ndst, src, sl) == 0)) {
                            text_line(&out, "    movsd %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                        }
                        i = next;
                        continue;
                    }
                }
            }
            if (peep_split_two(t, tl, "cvtsi2sd", &dst, &dl, &src, &sl) && peep_is_xmm(dst, dl)) {
                int next = peep_next_code_line(lines, count, i + 1);
                if (next >= 0 && lines[next].len >= 4 && memcmp(lines[next].start, "    ", 4) == 0) {
                    const char *ndst = NULL, *nsrc = NULL;
                    size_t ndl = 0, nsl = 0;
                    if (peep_split_two(lines[next].trim, lines[next].trim_len, "movsd", &ndst, &ndl, &nsrc, &nsl) &&
                        peep_is_xmm(ndst, ndl) && nsl == dl && memcmp(nsrc, dst, dl) == 0 &&
                        peep_xmm_dead_after(lines, count, next + 1, dst, dl)) {
                        text_line(&out, "    cvtsi2sd %.*s, %.*s", (int)ndl, ndst, (int)sl, src);
                        i = next;
                        continue;
                    }
                }
            }
            if (tl >= 7 && memcmp(t, "cmp ", 4) == 0 && tl > 3 && memcmp(t + tl - 3, ", 0", 3) == 0) {
                const char *reg = t + 4;
                size_t rlen = tl - 7;
                int next = peep_next_code_line(lines, count, i + 1);
                if (peep_reg64_to_reg32(reg, rlen) != NULL && next >= 0 &&
                    peep_signed_or_eq_flag_user(lines[next].trim, lines[next].trim_len)) {
                    text_line(&out, "    test %.*s, %.*s", (int)rlen, reg, (int)rlen, reg);
                    continue;
                }
            }
            if (tl > 4 && memcmp(t, "jmp ", 4) == 0) {
                int next = peep_next_code_line(lines, count, i + 1);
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
#endif
