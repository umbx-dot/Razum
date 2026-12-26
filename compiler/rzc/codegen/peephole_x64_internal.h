#ifndef RAZUM_PEEPHOLE_X64_INTERNAL_H
#define RAZUM_PEEPHOLE_X64_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char *start;
    size_t len;
    const char *trim;
    size_t trim_len;
} PeepLine;

const char *peep_reg64_to_reg32(const char *reg, size_t len);
bool peep_is_xmm(const char *op, size_t len);
bool peep_is_stack_qword(const char *op, size_t len);
bool peep_is_mem_qword(const char *op, size_t len);
bool peep_is_reg64_or_stack(const char *op, size_t len);
bool peep_is_int_literal(const char *op, size_t len);
bool peep_flags_dead_after(const PeepLine *lines, int count, int start);
bool peep_signed_or_eq_flag_user(const char *line, size_t len);
bool peep_split_two(const char *trim, size_t len, const char *op, const char **dst, size_t *dst_len, const char **src, size_t *src_len);
int peep_next_code_line(const PeepLine *lines, int count, int start);
bool peep_reg64_overwritten_next(const PeepLine *lines, int count, int next, const char *reg, size_t rlen);
bool peep_xmm_dead_after(const PeepLine *lines, int count, int start, const char *xmm, size_t xlen);

#endif
