#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analysis/analysis.h"
#include "codegen/elf64/elf64_arch.h"
#include "common/text_buffer.h"

#define M64_BASE 0x00400000ULL
#define M64_CODE_OFF 0x100ULL

enum {
    M_ZERO = 0, M_AT = 1, M_V0 = 2, M_V1 = 3,
    M_A0 = 4, M_A1 = 5, M_A2 = 6, M_A3 = 7,
    M_A4 = 8, M_A5 = 9, M_A6 = 10, M_A7 = 11,
    M_T0 = 12, M_T1 = 13, M_T2 = 14, M_T3 = 15,
    M_S0 = 16, M_S1 = 17, M_S2 = 18, M_S3 = 19,
    M_S4 = 20, M_S5 = 21, M_S6 = 22, M_S7 = 23,
    M_T8 = 24, M_T9 = 25, M_SP = 29, M_FP = 30, M_RA = 31,
};

enum { MF_RES = 0, MF_TMP = 2, MF_TMP2 = 4, MF_ARG0 = 12 };

enum {
    M64_SYS_READ = 5000, M64_SYS_WRITE = 5001, M64_SYS_CLOSE = 5003,
    M64_SYS_MMAP = 5009, M64_SYS_CLONE = 5055, M64_SYS_EXIT = 5058,
    M64_SYS_GETPID = 5038, M64_SYS_GETCWD = 5077, M64_SYS_CHDIR = 5078,
    M64_SYS_NANOSLEEP = 5034, M64_SYS_EXIT_GROUP = 5205,
    M64_SYS_CLOCK_GETTIME = 5222, M64_SYS_OPENAT = 5247,
    M64_SYS_MKDIRAT = 5248, M64_SYS_NEWFSTATAT = 5252,
    M64_SYS_UNLINKAT = 5253, M64_SYS_RENAMEAT2 = 5311,
};

typedef enum { M64_FIX_JAL, M64_FIX_J, M64_FIX_RODATA, M64_FIX_DATA, M64_FIX_CODE } M64FixKind;

typedef struct { M64FixKind kind; uint32_t code_offset; uint32_t target; uint8_t reg; } M64Fixup;
typedef struct { M64FixKind kind; uint32_t data_offset; uint32_t target; } M64DataFixup;
typedef struct { const Symbol *symbol; int32_t offset; bool is_slice; bool is_ref; } M64Var;
typedef struct { const Function *function; int label; } M64Func;
typedef struct { const GlobalVariable *global; uint32_t offset; } M64Global;
typedef struct { int break_label; int continue_label; } M64Loop;

typedef struct {
    const Program *program;
    bool le;
    bool is_lib;
    TextBuffer code;
    TextBuffer rodata;
    TextBuffer data;
    M64Fixup *fixups;
    int fix_count, fix_cap;
    M64DataFixup *dfixups;
    int dfix_count, dfix_cap;
    int32_t *labels;
    int label_count, label_cap;
    M64Func *funcs;
    int func_count;
    M64Global *globals;
    int global_count;
    const Function *cur_fn;
    M64Var *vars;
    int var_count, var_cap;
    int32_t frame_size, sret_off, sret_base, sret_cursor, sret_end;
    int epilogue_label;
    M64Loop loops[64];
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
} M64Ctx;

void m64_b1(TextBuffer *b, uint8_t v);
void m64_b2(TextBuffer *b, bool le, uint16_t v);
void m64_b4(TextBuffer *b, bool le, uint32_t v);
void m64_b8(TextBuffer *b, bool le, uint64_t v);
void m64_put4(char *dst, bool le, uint32_t v);
void m64_put8(char *dst, bool le, uint64_t v);
int m64_new_label(M64Ctx *ctx);
void m64_bind_label(M64Ctx *ctx, int id);
void m64_add_fixup(M64Ctx *ctx, M64Fixup f);
void m64_add_dfixup(M64Ctx *ctx, M64DataFixup f);
uint32_t m64_add_cstr(M64Ctx *ctx, const char *s, size_t len);
uint32_t m64_add_rodata8(M64Ctx *ctx, const void *bytes);
bool m64_is_slice(const Shape *s);
bool m64_is_sret(const Shape *s);
int32_t m64_align16(int32_t n);
M64Var *m64_find_var(M64Ctx *ctx, const Symbol *sym);
int m64_find_fn_label(const M64Ctx *ctx, const Function *fn);
uint32_t m64_find_glob_off(const M64Ctx *ctx, const GlobalVariable *g);
void m64_add_var(M64Ctx *ctx, M64Var v);
int32_t m64_alloc_sret_tmp(M64Ctx *ctx, int32_t size);
void m64_free_ctx(M64Ctx *ctx);

void m64_nop(M64Ctx *ctx);
void m64_r(M64Ctx *ctx, uint8_t rs, uint8_t rt, uint8_t rd, uint8_t sa, uint8_t fn);
void m64_i(M64Ctx *ctx, uint8_t op, uint8_t rs, uint8_t rt, uint16_t imm);
void m64_mov(M64Ctx *ctx, uint8_t rd, uint8_t rs);
void m64_li64(M64Ctx *ctx, uint8_t rd, uint64_t val);
void m64_ld(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_sd(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lb(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lbu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lh(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lhu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lw(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_lwu(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_sb(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_sh(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_sw(M64Ctx *ctx, uint8_t rt, uint8_t base, int16_t off);
void m64_daddiu(M64Ctx *ctx, uint8_t rt, uint8_t rs, int16_t imm);
void m64_daddu(M64Ctx *ctx, uint8_t rd, uint8_t rs, uint8_t rt);
void m64_dsubu(M64Ctx *ctx, uint8_t rd, uint8_t rs, uint8_t rt);
void m64_push(M64Ctx *ctx, uint8_t r);
void m64_pop(M64Ctx *ctx, uint8_t r);
void m64_push_f0(M64Ctx *ctx);
void m64_pop_f2(M64Ctx *ctx);
void m64_sub_fp(M64Ctx *ctx, uint8_t rd, int32_t off);
void m64_ld_fp(M64Ctx *ctx, uint8_t rd, int32_t off);
void m64_st_fp(M64Ctx *ctx, uint8_t rd, int32_t off);
void m64_adr_rodata(M64Ctx *ctx, uint8_t rd, uint32_t off);
void m64_adr_data(M64Ctx *ctx, uint8_t rd, uint32_t off);
void m64_adr_code(M64Ctx *ctx, uint8_t rd, int lbl);
void m64_jal(M64Ctx *ctx, int lbl);
void m64_b(M64Ctx *ctx, int lbl);
void m64_jr(M64Ctx *ctx, uint8_t rs);
void m64_jalr(M64Ctx *ctx, uint8_t rs);
void m64_syscall(M64Ctx *ctx);
void m64_sync(M64Ctx *ctx);
void m64_bcond_zero(M64Ctx *ctx, bool eq_zero, int lbl);
void m64_bcmp(M64Ctx *ctx, uint8_t op, uint8_t rs, uint8_t rt, int lbl);
void m64_bgez(M64Ctx *ctx, uint8_t rs, bool ge, int lbl);
void m64_fp_op(M64Ctx *ctx, uint8_t fmt, uint8_t ft, uint8_t fs, uint8_t fd, uint8_t fn);
void m64_dmfc1(M64Ctx *ctx, uint8_t rt, uint8_t fs);
void m64_dmtc1(M64Ctx *ctx, uint8_t rt, uint8_t fs);
void m64_ldc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off);
void m64_sdc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off);
void m64_lwc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off);
void m64_swc1(M64Ctx *ctx, uint8_t ft, uint8_t base, int16_t off);
void m64_load_v0(M64Ctx *ctx, ValueType t);
void m64_store_a1(M64Ctx *ctx, ValueType t);
void m64_narrow_v0(M64Ctx *ctx, ValueType t);
void m64_emit_cast(M64Ctx *ctx, ValueType from, ValueType to);
void m64_emit_rt_core(M64Ctx *ctx);
void m64_emit_rt_fs(M64Ctx *ctx);
void m64_emit_rt_proc(M64Ctx *ctx);
void m64_emit_rt_text(M64Ctx *ctx);
void m64_emit_rt_fmt(M64Ctx *ctx);
void m64_emit_rt_input(M64Ctx *ctx);
void m64_emit_addr(M64Ctx *ctx, const Expression *expr);
void m64_emit_binary(M64Ctx *ctx, const Expression *expr);
void m64_emit_expr(M64Ctx *ctx, const Expression *expr);
void m64_emit_slice_value(M64Ctx *ctx, const Expression *expr);
void m64_emit_copy_bytes(M64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size);
void m64_emit_zero_bytes(M64Ctx *ctx, uint8_t dst, int32_t size);
void m64_emit_list_expr(M64Ctx *ctx, const Expression *expr);
void m64_emit_init_agg(M64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void m64_emit_owner_drops(M64Ctx *ctx, const OwnerDrop *drops);
void m64_emit_defers(M64Ctx *ctx);
bool m64_emit_call_io(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_fs(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_atomic(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_sys(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_stdio(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_text(M64Ctx *ctx, const Expression *expr);
bool m64_emit_call_into(M64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr);
void m64_emit_call(M64Ctx *ctx, const Expression *expr);
void m64_emit_map_lookup(M64Ctx *ctx, const Expression *expr);
void m64_emit_slice_call(M64Ctx *ctx, const Expression *expr);
void m64_emit_append_call(M64Ctx *ctx, const Expression *expr);
void m64_emit_assign(M64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void m64_emit_switch(M64Ctx *ctx, const Statement *stmt);
void m64_emit_stmt(M64Ctx *ctx, const Statement *stmt);
bool m64_skip_builtin(const Function *fn);
int32_t m64_scan_stmt_sret(const Statement *stmt);
void m64_emit_function(M64Ctx *ctx, const Function *fn, int label);
void m64_emit_global_init(M64Ctx *ctx, uint32_t off, const Shape *shape, const Expression *init);
TextBuffer m64_emit_library(M64Ctx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer m64_emit_executable(M64Ctx *ctx);
