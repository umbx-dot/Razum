#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "analysis/analysis.h"
#include "codegen/elf64/elf64_arch.h"
#include "common/text_buffer.h"

#define LA64_BASE 0x00400000ULL
#define LA64_CODE_OFF 0x100ULL

typedef enum {
    LA64_FIX_BL,
    LA64_FIX_B,
    LA64_FIX_RODATA,
    LA64_FIX_DATA,
    LA64_FIX_CODE,
} LA64FixKind;

typedef struct {
    LA64FixKind kind;
    uint32_t code_offset;
    uint32_t target;
    uint8_t reg;
} LA64Fixup;

typedef struct {
    LA64FixKind kind;
    uint32_t data_offset;
    uint32_t target;
} LA64DataFixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    bool is_slice;
    bool is_ref;
} LA64Var;

typedef struct {
    const Function *function;
    int label;
} LA64Func;

typedef struct {
    const GlobalVariable *global;
    uint32_t offset;
} LA64Global;

typedef struct {
    int break_label;
    int continue_label;
} LA64Loop;

typedef struct {
    const Program *program;
    TextBuffer code;
    TextBuffer rodata;
    TextBuffer data;
    LA64Fixup *fixups;
    int fix_count;
    int fix_cap;
    LA64DataFixup *dfixups;
    int dfix_count;
    int dfix_cap;
    int32_t *labels;
    int label_count;
    int label_cap;
    LA64Func *funcs;
    int func_count;
    LA64Global *globals;
    int global_count;
    const Function *cur_fn;
    LA64Var *vars;
    int var_count;
    int var_cap;
    int32_t frame_size, sret_off, sret_base, sret_cursor, sret_end;
    int epilogue_label;
    LA64Loop loops[64];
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
} LA64Ctx;

void la64_b1(TextBuffer *b, uint8_t v);
void la64_b2(TextBuffer *b, uint16_t v);
void la64_b4(TextBuffer *b, uint32_t v);
void la64_b8(TextBuffer *b, uint64_t v);
void la64_put4(char *dst, uint32_t v);
void la64_put8(char *dst, uint64_t v);
int la64_new_label(LA64Ctx *ctx);
void la64_bind_label(LA64Ctx *ctx, int id);
void la64_add_fixup(LA64Ctx *ctx, LA64Fixup f);
void la64_add_dfixup(LA64Ctx *ctx, LA64DataFixup f);
uint32_t la64_add_cstr(LA64Ctx *ctx, const char *s, size_t len);
uint32_t la64_add_rodata8(LA64Ctx *ctx, const void *bytes);
bool la64_is_slice(const Shape *s);
bool la64_is_sret(const Shape *s);
int32_t la64_align16(int32_t n);
LA64Var *la64_find_var(LA64Ctx *ctx, const Symbol *sym);
int la64_find_fn_label(const LA64Ctx *ctx, const Function *fn);
uint32_t la64_find_glob_off(const LA64Ctx *ctx, const GlobalVariable *g);
void la64_add_var(LA64Ctx *ctx, LA64Var v);
int32_t la64_alloc_sret_tmp(LA64Ctx *ctx, int32_t size);
void la64_free_ctx(LA64Ctx *ctx);

void la64_li64(TextBuffer *c, uint8_t rd, uint64_t val);
void la64_push_reg(TextBuffer *c, uint8_t r);
void la64_pop_reg(TextBuffer *c, uint8_t r);
void la64_push_a0(TextBuffer *c);
void la64_pop_a1(TextBuffer *c);
void la64_pop_a0(TextBuffer *c);
void la64_push_f0(TextBuffer *c);
void la64_pop_f1(TextBuffer *c);
void la64_sub_fp(TextBuffer *c, uint8_t rd, int32_t off);
void la64_ld_fp(TextBuffer *c, uint8_t rd, int32_t off);
void la64_st_fp(TextBuffer *c, uint8_t rd, int32_t off);
void la64_adr_rodata(LA64Ctx *ctx, uint8_t rd, uint32_t off);
void la64_adr_data(LA64Ctx *ctx, uint8_t rd, uint32_t off);
void la64_adr_code(LA64Ctx *ctx, uint8_t rd, int lbl);
void la64_bl(LA64Ctx *ctx, int lbl);
void la64_b(LA64Ctx *ctx, int lbl);
void la64_bcond_zero(LA64Ctx *ctx, bool eq_zero, int lbl);
void la64_load_a0(TextBuffer *c, ValueType t);
void la64_store_a1(TextBuffer *c, ValueType t);
void la64_narrow_a0(TextBuffer *c, ValueType t);
void la64_emit_cast(LA64Ctx *ctx, ValueType from, ValueType to);

void la64_emit_rt_core(LA64Ctx *ctx);
void la64_emit_rt_fs(LA64Ctx *ctx);
void la64_emit_rt_proc(LA64Ctx *ctx);
void la64_emit_rt_text(LA64Ctx *ctx);
void la64_emit_rt_fmt(LA64Ctx *ctx);
void la64_emit_rt_input(LA64Ctx *ctx);

void la64_emit_addr(LA64Ctx *ctx, const Expression *expr);
void la64_emit_binary(LA64Ctx *ctx, const Expression *expr);
void la64_emit_expr(LA64Ctx *ctx, const Expression *expr);
void la64_emit_slice_value(LA64Ctx *ctx, const Expression *expr);
void la64_emit_copy_bytes(LA64Ctx *ctx, uint8_t dst, uint8_t src, int32_t size);
void la64_emit_zero_bytes(LA64Ctx *ctx, uint8_t dst, int32_t size);
void la64_emit_list_expr(LA64Ctx *ctx, const Expression *expr);
void la64_emit_init_agg(LA64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void la64_emit_owner_drops(LA64Ctx *ctx, const OwnerDrop *drops);
void la64_emit_defers(LA64Ctx *ctx);

bool la64_emit_call_io(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_fs(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_atomic(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_sys(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_stdio(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_text(LA64Ctx *ctx, const Expression *expr);
bool la64_emit_call_into(LA64Ctx *ctx, const Expression *expr, int32_t dst_off, bool dst_is_ptr);
void la64_emit_call(LA64Ctx *ctx, const Expression *expr);
void la64_emit_map_lookup(LA64Ctx *ctx, const Expression *expr);
void la64_emit_slice_call(LA64Ctx *ctx, const Expression *expr);
void la64_emit_append_call(LA64Ctx *ctx, const Expression *expr);

void la64_emit_assign(LA64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void la64_emit_switch(LA64Ctx *ctx, const Statement *stmt);
void la64_emit_stmt(LA64Ctx *ctx, const Statement *stmt);
bool la64_skip_builtin(const Function *fn);
int32_t la64_scan_stmt_sret(const Statement *stmt);
void la64_emit_function(LA64Ctx *ctx, const Function *fn, int label);
void la64_emit_global_init(LA64Ctx *ctx, uint32_t off, const Shape *shape, const Expression *init);
TextBuffer la64_emit_library(LA64Ctx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer la64_emit_executable(LA64Ctx *ctx);
