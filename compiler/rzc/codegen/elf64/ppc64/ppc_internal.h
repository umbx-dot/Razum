#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analysis/analysis.h"
#include "codegen/elf64/elf64_arch.h"
#include "common/text_buffer.h"

#define PPC_BASE 0x10000000ULL
#define PPC_CODE_OFF 0x100ULL

#define PPC_R0 0
#define PPC_SP 1
#define PPC_R2 2
#define PPC_A0 3
#define PPC_A1 4
#define PPC_A2 5
#define PPC_A3 6
#define PPC_A4 7
#define PPC_A5 8
#define PPC_A6 9
#define PPC_A7 10
#define PPC_T0 11
#define PPC_T1 12
#define PPC_FP 31

typedef enum { PPC_FIX_BL, PPC_FIX_B, PPC_FIX_RODATA, PPC_FIX_DATA, PPC_FIX_CODE } PPCFixKind;

typedef struct {
    PPCFixKind kind;
    uint32_t code_offset;
    uint32_t target;
    uint8_t reg;
} PPCFixup;

typedef struct {
    PPCFixKind kind;
    uint32_t data_offset;
    uint32_t target;
} PPCDataFixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    bool is_slice;
    bool is_ref;
} PPCVar;

typedef struct { const Function *function; int label; } PPCFunc;
typedef struct { const GlobalVariable *global; uint32_t offset; } PPCGlobal;
typedef struct { int break_label; int continue_label; } PPCLoop;

typedef struct {
    const Program *program;
    bool little_endian;
    TextBuffer code, rodata, data;
    PPCFixup *fixups;
    int fix_count, fix_cap;
    PPCDataFixup *dfixups;
    int dfix_count, dfix_cap;
    int32_t *labels;
    int label_count, label_cap;
    PPCFunc *funcs;
    int func_count;
    PPCGlobal *globals;
    int global_count;
    const Function *cur_fn;
    PPCVar *vars;
    int var_count, var_cap;
    int32_t frame_size, sret_off, sret_base, sret_cursor, sret_end;
    int epilogue_label;
    PPCLoop loops[64];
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
} PPCCtx;

void ppc_b1(TextBuffer *b, uint8_t v);
void ppc_b2(TextBuffer *b, bool le, uint16_t v);
void ppc_b4(TextBuffer *b, bool le, uint32_t v);
void ppc_b8(TextBuffer *b, bool le, uint64_t v);
void ppc_put4(char *dst, bool le, uint32_t v);
void ppc_put8(char *dst, bool le, uint64_t v);
void ppc_emit(PPCCtx *ctx, uint32_t insn);
int ppc_new_label(PPCCtx *ctx);
void ppc_bind_label(PPCCtx *ctx, int id);
void ppc_add_fixup(PPCCtx *ctx, PPCFixup f);
void ppc_add_dfixup(PPCCtx *ctx, PPCDataFixup f);
uint32_t ppc_add_cstr(PPCCtx *ctx, const char *s, size_t len);
uint32_t ppc_add_rodata8(PPCCtx *ctx, const void *bytes);
bool ppc_is_slice(const Shape *s);
bool ppc_is_sret(const Shape *s);
int32_t ppc_align16(int32_t n);
PPCVar *ppc_find_var(PPCCtx *ctx, const Symbol *sym);
int ppc_find_fn_label(const PPCCtx *ctx, const Function *fn);
uint32_t ppc_find_glob_off(const PPCCtx *ctx, const GlobalVariable *g);
void ppc_add_var(PPCCtx *ctx, PPCVar v);
int32_t ppc_alloc_sret_tmp(PPCCtx *ctx, int32_t size);
void ppc_free_ctx(PPCCtx *ctx);

void ppc_li64(PPCCtx *ctx, uint8_t rd, uint64_t val);
void ppc_mr(PPCCtx *ctx, uint8_t rd, uint8_t rs);
void ppc_addi(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t simm);
void ppc_add(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb);
void ppc_sub(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb);
void ppc_neg(PPCCtx *ctx, uint8_t rd, uint8_t ra);
void ppc_mulld(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb);
void ppc_divd(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb);
void ppc_divdu(PPCCtx *ctx, uint8_t rd, uint8_t ra, uint8_t rb);
void ppc_ld(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t disp);
void ppc_std(PPCCtx *ctx, uint8_t rs, uint8_t ra, int32_t disp);
void ppc_lbz(PPCCtx *ctx, uint8_t rd, uint8_t ra, int32_t disp);
void ppc_stb(PPCCtx *ctx, uint8_t rs, uint8_t ra, int32_t disp);
void ppc_lfd(PPCCtx *ctx, uint8_t frd, uint8_t ra, int32_t disp);
void ppc_stfd(PPCCtx *ctx, uint8_t frs, uint8_t ra, int32_t disp);
void ppc_push_reg(PPCCtx *ctx, uint8_t r);
void ppc_pop_reg(PPCCtx *ctx, uint8_t r);
void ppc_push_a0(PPCCtx *ctx);
void ppc_pop_a1(PPCCtx *ctx);
void ppc_pop_a0(PPCCtx *ctx);
void ppc_push_f1(PPCCtx *ctx);
void ppc_pop_f2(PPCCtx *ctx);
void ppc_sp_alloc(PPCCtx *ctx, int32_t bytes);
void ppc_sp_free(PPCCtx *ctx, int32_t bytes);
void ppc_sub_fp(PPCCtx *ctx, uint8_t rd, int32_t off);
void ppc_ld_fp(PPCCtx *ctx, uint8_t rd, int32_t off);
void ppc_st_fp(PPCCtx *ctx, uint8_t rs, int32_t off);
void ppc_prologue_leaf(PPCCtx *ctx, int32_t frame);
void ppc_epilogue_leaf(PPCCtx *ctx);
void ppc_syscall(PPCCtx *ctx);
void ppc_adr_rodata(PPCCtx *ctx, uint8_t rd, uint32_t off);
void ppc_adr_data(PPCCtx *ctx, uint8_t rd, uint32_t off);
void ppc_adr_code(PPCCtx *ctx, uint8_t rd, int lbl);
void ppc_bl(PPCCtx *ctx, int lbl);
void ppc_b(PPCCtx *ctx, int lbl);
void ppc_bcond(PPCCtx *ctx, uint32_t cr_bit, bool if_set, int lbl);
void ppc_bcond_zero(PPCCtx *ctx, bool eq_zero, int lbl);
void ppc_cmpd(PPCCtx *ctx, uint8_t ra, uint8_t rb);
void ppc_cmpld(PPCCtx *ctx, uint8_t ra, uint8_t rb);
void ppc_cmpdi(PPCCtx *ctx, uint8_t ra, int32_t simm);
void ppc_cmpldi(PPCCtx *ctx, uint8_t ra, uint32_t uimm);
void ppc_load_a0(PPCCtx *ctx, ValueType t);
void ppc_store_a1(PPCCtx *ctx, ValueType t);
void ppc_narrow_a0(PPCCtx *ctx, ValueType t);
void ppc_emit_cast(PPCCtx *ctx, ValueType from, ValueType to);
void ppc_emit_fp_binop(PPCCtx *ctx, Operator op, ValueType ot);
void ppc_emit_int_cmp(PPCCtx *ctx, Operator op, bool uns);

void ppc_emit_rt_core(PPCCtx *ctx);
void ppc_emit_rt_fs(PPCCtx *ctx);
void ppc_emit_rt_proc(PPCCtx *ctx);
void ppc_emit_rt_text(PPCCtx *ctx);
void ppc_emit_rt_fmt(PPCCtx *ctx);
void ppc_emit_rt_input(PPCCtx *ctx);

void ppc_emit_addr(PPCCtx *ctx, const Expression *expr);
void ppc_emit_binary(PPCCtx *ctx, const Expression *expr);
void ppc_emit_expr(PPCCtx *ctx, const Expression *expr);
void ppc_emit_slice_value(PPCCtx *ctx, const Expression *expr);
void ppc_emit_copy_bytes(PPCCtx *ctx, uint8_t dst, uint8_t src, int32_t size);
void ppc_emit_zero_bytes(PPCCtx *ctx, uint8_t dst, int32_t size);
void ppc_emit_list_expr(PPCCtx *ctx, const Expression *expr);
void ppc_emit_init_agg(PPCCtx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void ppc_emit_owner_drops(PPCCtx *ctx, const OwnerDrop *drops);
void ppc_emit_defers(PPCCtx *ctx);

bool ppc_emit_call_io(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_fs(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_atomic(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_sys(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_stdio(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_text(PPCCtx *ctx, const Expression *expr);
bool ppc_emit_call_into(PPCCtx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr);
void ppc_emit_call(PPCCtx *ctx, const Expression *expr);
void ppc_emit_map_lookup(PPCCtx *ctx, const Expression *expr);
void ppc_emit_slice_call(PPCCtx *ctx, const Expression *expr);
void ppc_emit_append_call(PPCCtx *ctx, const Expression *expr);

void ppc_emit_assign(PPCCtx *ctx, const Expression *target, Operator op, const Expression *rhs);
void ppc_emit_switch(PPCCtx *ctx, const Statement *stmt);
void ppc_emit_stmt(PPCCtx *ctx, const Statement *stmt);
bool ppc_skip_builtin(const Function *fn);
int32_t ppc_scan_stmt_sret(const Statement *stmt);
void ppc_emit_function(PPCCtx *ctx, const Function *fn, int label);
void ppc_emit_global_init(PPCCtx *ctx, uint32_t off, const Shape *shape, const Expression *init);
TextBuffer ppc_emit_library(PPCCtx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer ppc_emit_executable(PPCCtx *ctx);
