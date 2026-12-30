#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analysis/analysis.h"
#include "codegen/elf64/elf64_arch.h"
#include "common/text_buffer.h"

#define S64_BASE 0x00100000ULL
#define S64_CODE_OFF 0x100ULL
#define S64_BIAS 2047
#define S64_FRAME_MIN 192

enum {
    S_G0 = 0, S_G1 = 1, S_G2 = 2, S_G3 = 3, S_G4 = 4, S_G5 = 5,
    S_O0 = 8, S_O1 = 9, S_O2 = 10, S_O3 = 11, S_O4 = 12, S_O5 = 13,
    S_SP = 14, S_O7 = 15,
    S_L0 = 16, S_L1 = 17, S_L2 = 18, S_L3 = 19, S_L4 = 20, S_L5 = 21, S_L6 = 22, S_L7 = 23,
    S_I0 = 24, S_I1 = 25, S_I2 = 26, S_I3 = 27, S_I4 = 28, S_I5 = 29,
    S_FP = 30, S_I7 = 31,
};

enum { SF_RES = 0, SF_TMP = 2, SF_TMP2 = 4 };

enum {
    S64_SYS_EXIT = 1, S64_SYS_READ = 3, S64_SYS_WRITE = 4, S64_SYS_CLOSE = 6,
    S64_SYS_CHDIR = 12, S64_SYS_GETPID = 20, S64_SYS_MMAP = 71,
    S64_SYS_GETCWD = 119, S64_SYS_EXIT_GROUP = 188, S64_SYS_CLONE = 217,
    S64_SYS_NANOSLEEP = 249, S64_SYS_CLOCK_GETTIME = 257,
    S64_SYS_OPENAT = 284, S64_SYS_MKDIRAT = 285, S64_SYS_NEWFSTATAT = 289,
    S64_SYS_UNLINKAT = 290, S64_SYS_RENAMEAT2 = 345,
};

typedef enum { S64_FIX_CALL, S64_FIX_BA, S64_FIX_RODATA, S64_FIX_DATA, S64_FIX_CODE } S64FixKind;

typedef struct { S64FixKind kind; uint32_t code_offset; uint32_t target; uint8_t reg; } S64Fixup;
typedef struct { S64FixKind kind; uint32_t data_offset; uint32_t target; } S64DataFixup;
typedef struct { const Symbol *symbol; int32_t offset; bool is_slice; bool is_ref; } S64Var;
typedef struct { const Function *function; int label; } S64Func;
typedef struct { const GlobalVariable *global; uint32_t offset; } S64Global;
typedef struct { int break_label; int continue_label; } S64Loop;

typedef struct {
    const Program *program;
    bool is_lib;
    TextBuffer code;
    TextBuffer rodata;
    TextBuffer data;
    S64Fixup *fixups;
    int fix_count, fix_cap;
    S64DataFixup *dfixups;
    int dfix_count, dfix_cap;
    int32_t *labels;
    int label_count, label_cap;
    S64Func *funcs;
    int func_count;
    S64Global *globals;
    int global_count;
    const Function *cur_fn;
    S64Var *vars;
    int var_count, var_cap;
    int32_t frame_size, sret_off, sret_base, sret_cursor, sret_end;
    int epilogue_label;
    S64Loop loops[64];
    int loop_depth;
    const Statement *defers[64];
    int defer_count;
    int rt_write, rt_strlen, rt_write_cstr, rt_write_i64, rt_write_u64, rt_write_f64;
    int rt_alloc, rt_memcpy, rt_memset, rt_getenv, rt_write_file, rt_read_file;
    int rt_stat_kind, rt_file_size, rt_getwd, rt_go_spawn;
    int rt_strcmp, rt_text_copy, rt_text_concat, rt_find_char, rt_find_byte, rt_json_ascii_end;
    int rt_int_to_text, rt_ulong_to_text, rt_double_to_text, rt_parse_int, rt_parse_double;
    int rt_read_input, rt_read_int, rt_read_double;
    uint32_t envp_off;
    bool has_error;
} S64Ctx;

void s64_b1(TextBuffer *b, uint8_t v);
void s64_b2(TextBuffer *b, uint16_t v);
void s64_b4(TextBuffer *b, uint32_t v);
void s64_b8(TextBuffer *b, uint64_t v);
void s64_put4(char *dst, uint32_t v);
void s64_put8(char *dst, uint64_t v);
int s64_new_label(S64Ctx *ctx);
void s64_bind_label(S64Ctx *ctx, int id);
void s64_add_fixup(S64Ctx *ctx, S64Fixup f);
void s64_add_dfixup(S64Ctx *ctx, S64DataFixup f);
uint32_t s64_add_cstr(S64Ctx *ctx, const char *s, size_t len);
uint32_t s64_add_rodata8(S64Ctx *ctx, const void *bytes);
bool s64_is_slice(const Shape *s);
bool s64_is_sret(const Shape *s);
int32_t s64_align16(int32_t n);
S64Var *s64_find_var(S64Ctx *ctx, const Symbol *sym);
int s64_find_fn_label(const S64Ctx *ctx, const Function *fn);
uint32_t s64_find_glob_off(const S64Ctx *ctx, const GlobalVariable *g);
void s64_add_var(S64Ctx *ctx, S64Var v);
int32_t s64_alloc_sret_tmp(S64Ctx *ctx, int32_t size);
void s64_free_ctx(S64Ctx *ctx);

void s64_nop(S64Ctx *ctx);
void s64_alu_r(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t rs2);
void s64_alu_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int16_t imm);
void s64_sh_r(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t rs2);
void s64_sh_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, uint8_t sh);
void s64_mov(S64Ctx *ctx, uint8_t rd, uint8_t rs);
void s64_li64(S64Ctx *ctx, uint8_t rd, uint64_t val);
void s64_ld_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int32_t off);
void s64_st_i(S64Ctx *ctx, uint8_t op3, uint8_t rd, uint8_t rs1, int32_t off);
void s64_ldx(S64Ctx *ctx, uint8_t rd, uint8_t base, int32_t off);
void s64_stx(S64Ctx *ctx, uint8_t rd, uint8_t base, int32_t off);
void s64_ldd(S64Ctx *ctx, uint8_t fd, uint8_t base, int32_t off);
void s64_std(S64Ctx *ctx, uint8_t fd, uint8_t base, int32_t off);
void s64_push(S64Ctx *ctx, uint8_t r);
void s64_pop(S64Ctx *ctx, uint8_t r);
void s64_push_f0(S64Ctx *ctx);
void s64_pop_f2(S64Ctx *ctx);
void s64_sub_fp(S64Ctx *ctx, uint8_t rd, int32_t off);
void s64_ld_fp(S64Ctx *ctx, uint8_t rd, int32_t off);
void s64_st_fp(S64Ctx *ctx, uint8_t rd, int32_t off);
void s64_sp_addr(S64Ctx *ctx, uint8_t rd, int32_t off);
void s64_adr_rodata(S64Ctx *ctx, uint8_t rd, uint32_t off);
void s64_adr_data(S64Ctx *ctx, uint8_t rd, uint32_t off);
void s64_adr_code(S64Ctx *ctx, uint8_t rd, int lbl);
void s64_call(S64Ctx *ctx, int lbl);
void s64_b(S64Ctx *ctx, int lbl);
void s64_jmpl_reg(S64Ctx *ctx, uint8_t rs1, uint8_t rd);
void s64_ret_leaf(S64Ctx *ctx);
void s64_save(S64Ctx *ctx, int32_t frame);
void s64_ret_restore(S64Ctx *ctx);
void s64_syscall(S64Ctx *ctx);
void s64_membar(S64Ctx *ctx);
void s64_cas(S64Ctx *ctx, bool is64, uint8_t rs1, uint8_t rs2, uint8_t rd);
void s64_bpcc(S64Ctx *ctx, uint8_t cond, int32_t disp);
void s64_bcond_zero(S64Ctx *ctx, bool eq_zero, int lbl);
void s64_bcmp(S64Ctx *ctx, uint8_t cond, uint8_t rs1, uint8_t rs2, int lbl);
void s64_fp1(S64Ctx *ctx, uint8_t fd, uint8_t rs1, uint16_t opf, uint8_t rs2);
void s64_fp2(S64Ctx *ctx, uint8_t rs1, uint16_t opf, uint8_t rs2);
void s64_f_to_x(S64Ctx *ctx, uint8_t rd, uint8_t fs);
void s64_x_to_f(S64Ctx *ctx, uint8_t fd, uint8_t rs);
void s64_load_o0(S64Ctx *ctx, ValueType t);
void s64_store_o1(S64Ctx *ctx, ValueType t);
void s64_narrow_o0(S64Ctx *ctx, ValueType t);
void s64_emit_cast(S64Ctx *ctx, ValueType from, ValueType to);
void s64_emit_rt_core(S64Ctx *ctx);
void s64_emit_rt_fs(S64Ctx *ctx);
void s64_emit_rt_proc(S64Ctx *ctx);
void s64_emit_rt_text(S64Ctx *ctx);
void s64_emit_rt_fmt(S64Ctx *ctx);
void s64_emit_rt_input(S64Ctx *ctx);
void s64_emit_addr(S64Ctx *ctx, const Expression *expr);
void s64_emit_binary(S64Ctx *ctx, const Expression *expr);
void s64_emit_expr(S64Ctx *ctx, const Expression *expr);
void s64_emit_slice_value(S64Ctx *ctx, const Expression *expr);
void s64_emit_copy_bytes(S64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size);
void s64_emit_zero_bytes(S64Ctx *ctx, uint8_t dst, int32_t size);
void s64_emit_list_expr(S64Ctx *ctx, const Expression *expr);
void s64_emit_init_agg(S64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void s64_emit_owner_drops(S64Ctx *ctx, const OwnerDrop *drops);
void s64_emit_defers(S64Ctx *ctx);
bool s64_emit_call_io(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_fs(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_atomic(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_sys(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_stdio(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_text(S64Ctx *ctx, const Expression *expr);
bool s64_emit_call_into(S64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr);
void s64_emit_call(S64Ctx *ctx, const Expression *expr);
void s64_emit_map_lookup(S64Ctx *ctx, const Expression *expr);
void s64_emit_slice_call(S64Ctx *ctx, const Expression *expr);
void s64_emit_append_call(S64Ctx *ctx, const Expression *expr);
void s64_emit_assign(S64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void s64_emit_switch(S64Ctx *ctx, const Statement *stmt);
void s64_emit_stmt(S64Ctx *ctx, const Statement *stmt);
bool s64_skip_builtin(const Function *fn);
int32_t s64_scan_stmt_sret(const Statement *stmt);
void s64_emit_function(S64Ctx *ctx, const Function *fn, int label);
void s64_emit_global_init(S64Ctx *ctx, uint32_t off, const Shape *shape, const Expression *init);
TextBuffer s64_emit_library(S64Ctx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer s64_emit_executable(S64Ctx *ctx);
