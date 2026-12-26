#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analysis/analysis.h"
#include "codegen/elf64/elf64_arch.h"
#include "common/text_buffer.h"

#define S390_BASE 0x00400000ULL
#define S390_CODE_OFF 0x100ULL

typedef enum {
    S390_FIX_REL32_LABEL,
    S390_FIX_LARL_RODATA,
    S390_FIX_LARL_DATA,
} S390FixKind;

typedef struct {
    S390FixKind kind;
    uint32_t insn_offset;
    uint32_t target;
} S390Fixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    bool is_slice;
} S390Var;

typedef struct {
    const Function *function;
    int label;
} S390Func;

typedef struct {
    const GlobalVariable *global;
    uint32_t offset;
} S390Global;

typedef struct {
    int break_label;
    int continue_label;
} S390Loop;

typedef struct {
    const Program *program;
    TextBuffer code;
    TextBuffer rodata;
    TextBuffer data;
    S390Fixup *fixups;
    int fix_count;
    int fix_cap;
    int32_t *labels;
    int label_count;
    int label_cap;
    S390Func *funcs;
    int func_count;
    S390Global *globals;
    int global_count;
    const Function *cur_fn;
    S390Var *vars;
    int var_count;
    int var_cap;
    int32_t frame_size;
    int epilogue_label;
    S390Loop loops[64];
    int loop_depth;
    int rt_write;
    int rt_strlen;
    int rt_write_cstr;
    int rt_write_i64;
    int rt_alloc;
    int rt_getenv;
    int rt_write_file;
    int rt_read_file;
    int rt_stat_kind;
    int rt_file_size;
    int rt_getwd;
    int rt_go_spawn;
    uint32_t envp_off;
    bool has_error;
} S390Ctx;

void s390_b1(TextBuffer *b, uint8_t v);
void s390_be2(TextBuffer *b, uint16_t v);
void s390_be4(TextBuffer *b, uint32_t v);
void s390_be8(TextBuffer *b, uint64_t v);
void s390_put_be4(char *dst, uint32_t v);
void s390_put_be8(char *dst, uint64_t v);
int s390_new_label(S390Ctx *ctx);
void s390_bind_label(S390Ctx *ctx, int id);
void s390_add_fixup(S390Ctx *ctx, S390Fixup f);
uint32_t s390_add_cstr(S390Ctx *ctx, const char *s, size_t len);
uint32_t s390_add_rodata8_be(S390Ctx *ctx, double v);
bool s390_is_slice(const Shape *s);
S390Var *s390_find_var(S390Ctx *ctx, const Symbol *sym);
int s390_find_fn_label(const S390Ctx *ctx, const Function *fn);
uint32_t s390_find_glob_off(const S390Ctx *ctx, const GlobalVariable *g);
void s390_add_var(S390Ctx *ctx, S390Var v);

void s390_rre(TextBuffer *c, uint16_t op, uint8_t r1, uint8_t r2);
void s390_rxy(TextBuffer *c, uint8_t op1, uint8_t op2, uint8_t r1, uint8_t x2, uint8_t b2, int32_t d20);
void s390_li64(TextBuffer *c, uint8_t r, uint64_t val);
void s390_agfi(TextBuffer *c, uint8_t r, int32_t imm);
void s390_push_r2(TextBuffer *c);
void s390_pop_r3(TextBuffer *c);
void s390_pop_r2(TextBuffer *c);
void s390_push_f0(TextBuffer *c);
void s390_pop_f2(TextBuffer *c);
void s390_brasl(S390Ctx *ctx, int lbl);
void s390_brcl(S390Ctx *ctx, uint8_t mask, int lbl);
void s390_larl_rodata(S390Ctx *ctx, uint8_t r, uint32_t off);
void s390_larl_data(S390Ctx *ctx, uint8_t r, uint32_t off);
void s390_larl_code(S390Ctx *ctx, uint8_t r, int lbl);
void s390_load_r2(TextBuffer *c, ValueType t);
void s390_store_r3(TextBuffer *c, ValueType t);

void s390_emit_rt_core(S390Ctx *ctx);
void s390_emit_rt_fs(S390Ctx *ctx);
void s390_emit_rt_proc(S390Ctx *ctx);

void s390_emit_addr(S390Ctx *ctx, const Expression *expr);
void s390_emit_binary(S390Ctx *ctx, const Expression *expr);
void s390_emit_expr(S390Ctx *ctx, const Expression *expr);
bool s390_emit_call_io(S390Ctx *ctx, const Expression *expr);
bool s390_emit_call_fs(S390Ctx *ctx, const Expression *expr);
void s390_emit_call(S390Ctx *ctx, const Expression *expr);
void s390_emit_assign(S390Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void s390_emit_stmt(S390Ctx *ctx, const Statement *stmt);
bool s390_skip_builtin(const Function *fn);
void s390_emit_function(S390Ctx *ctx, const Function *fn, int label);
TextBuffer s390_emit_library(S390Ctx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer s390_emit_executable(S390Ctx *ctx);
