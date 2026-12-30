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
    S390_FIX_DATA_PTR_RODATA,
    S390_FIX_DATA_PTR_CODE,
    S390_FIX_DATA_PTR_DATA,
} S390FixKind;

typedef struct {
    S390FixKind kind;
    uint32_t insn_offset;
    uint32_t target;
} S390Fixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    int32_t buf_offset;
    int32_t size;
    bool is_slice;
    bool is_ref;
    bool from_stack_arg;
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
    int32_t return_slot_off;
    bool has_return_slot;
    int epilogue_label;
    S390Loop loops[64];
    int loop_depth;
    const Statement *defers[32];
    int defer_count;
    int rt_write;
    int rt_strlen;
    int rt_write_cstr;
    int rt_write_i64;
    int rt_write_u64;
    int rt_write_double;
    int rt_alloc;
    int rt_memcpy;
    int rt_memset;
    int rt_getenv;
    int rt_write_file;
    int rt_read_file;
    int rt_stat_kind;
    int rt_file_size;
    int rt_getwd;
    int rt_go_spawn;
    int rt_thread_clone;
    int rt_strcmp;
    int rt_text_copy;
    int rt_text_concat;
    int rt_text_from_int;
    int rt_text_from_uint;
    int rt_text_from_double;
    int rt_text_parse_int;
    int rt_text_parse_double;
    int rt_read_line;
    int rt_read_int;
    int rt_read_double;
    int rt_find_byte;
    int rt_json_ascii_end;
    int rt_copy_u32;
    int rt_fill_u32;
    int rt_bounds_trap;
    uint32_t envp_off;
    bool has_error;
} S390Ctx;

void s390_b1(TextBuffer *b, uint8_t v);
void s390_be2(TextBuffer *b, uint16_t v);
void s390_be4(TextBuffer *b, uint32_t v);
void s390_be8(TextBuffer *b, uint64_t v);
void s390_put_be2(char *dst, uint16_t v);
void s390_put_be4(char *dst, uint32_t v);
void s390_put_be8(char *dst, uint64_t v);
int s390_new_label(S390Ctx *ctx);
void s390_bind_label(S390Ctx *ctx, int id);
void s390_add_fixup(S390Ctx *ctx, S390Fixup f);
uint32_t s390_add_cstr(S390Ctx *ctx, const char *s, size_t len);
uint32_t s390_add_rodata8_be(S390Ctx *ctx, double v);
bool s390_is_slice(const Shape *s);
bool s390_is_ref_param(const Symbol *sym);
S390Var *s390_find_var(S390Ctx *ctx, const Symbol *sym);
int s390_find_fn_label(const S390Ctx *ctx, const Function *fn);
uint32_t s390_find_glob_off(const S390Ctx *ctx, const GlobalVariable *g);
void s390_add_var(S390Ctx *ctx, S390Var v);
bool s390_is_narrow_int(ValueType t);
bool s390_is_unsigned(ValueType t);

void s390_rre(TextBuffer *c, uint16_t op, uint8_t r1, uint8_t r2);
void s390_rrf(TextBuffer *c, uint16_t op, uint8_t m3, uint8_t m4, uint8_t r1, uint8_t r2);
void s390_rs(TextBuffer *c, uint8_t op, uint8_t r1, uint8_t r3, uint8_t b2, uint16_t d12);
void s390_rsy(TextBuffer *c, uint8_t op1, uint8_t op2, uint8_t r1, uint8_t r3, uint8_t b2, int32_t d20);
void s390_rxy(TextBuffer *c, uint8_t op1, uint8_t op2, uint8_t r1, uint8_t x2, uint8_t b2, int32_t d20);
void s390_li64(TextBuffer *c, uint8_t r, uint64_t val);
void s390_agfi(TextBuffer *c, uint8_t r, int32_t imm);
void s390_mem_barrier(TextBuffer *c);
void s390_narrow_r2(TextBuffer *c, ValueType t);
void s390_push_r(TextBuffer *c, uint8_t r);
void s390_pop_r(TextBuffer *c, uint8_t r);
void s390_push_r2(TextBuffer *c);
void s390_pop_r3(TextBuffer *c);
void s390_pop_r2(TextBuffer *c);
void s390_push_f0(TextBuffer *c);
void s390_pop_f2(TextBuffer *c);
void s390_load_frame_g(TextBuffer *c, uint8_t r, int32_t disp);
void s390_store_frame_g(TextBuffer *c, uint8_t r, int32_t disp);
void s390_load_frame_f(TextBuffer *c, uint8_t fr, int32_t disp);
void s390_store_frame_f(TextBuffer *c, uint8_t fr, int32_t disp);
void s390_brasl(S390Ctx *ctx, int lbl);
void s390_brcl(S390Ctx *ctx, uint8_t mask, int lbl);
void s390_larl_rodata(S390Ctx *ctx, uint8_t r, uint32_t off);
void s390_larl_data(S390Ctx *ctx, uint8_t r, uint32_t off);
void s390_larl_code(S390Ctx *ctx, uint8_t r, int lbl);
void s390_load_r2(TextBuffer *c, ValueType t);
void s390_store_r3(TextBuffer *c, ValueType t);

void s390_emit_rt_core(S390Ctx *ctx);
void s390_emit_rt_text(S390Ctx *ctx);
void s390_emit_rt_text_fp(S390Ctx *ctx);
void s390_emit_rt_misc(S390Ctx *ctx);
void s390_emit_rt_fs(S390Ctx *ctx);
void s390_emit_rt_proc(S390Ctx *ctx);
void s390_emit_expr_cast(S390Ctx *ctx, const Expression *expr);
void s390_emit_expr_new(S390Ctx *ctx, const Expression *expr);
void s390_emit_expr_list(S390Ctx *ctx, const Expression *expr);
void s390_emit_addr(S390Ctx *ctx, const Expression *expr);
void s390_emit_binary(S390Ctx *ctx, const Expression *expr);
void s390_emit_expr(S390Ctx *ctx, const Expression *expr);
void s390_emit_slice_expr(S390Ctx *ctx, const Expression *expr);
void s390_emit_zero_bytes(S390Ctx *ctx, int32_t size);
void s390_emit_copy_bytes(S390Ctx *ctx, int32_t size);
void s390_emit_fill_aggregate(S390Ctx *ctx, int32_t base_disp, const Shape *shape, const Expression *init);
void s390_emit_append(S390Ctx *ctx, const Expression *expr);
void s390_emit_subslice(S390Ctx *ctx, const Expression *expr);
void s390_emit_shrink(S390Ctx *ctx, const Expression *expr);
void s390_emit_map_lookup(S390Ctx *ctx, const Expression *expr);
void s390_emit_record_call(S390Ctx *ctx, const Expression *expr, int slot_mode, int32_t slot_disp);
bool s390_emit_call_stdio(S390Ctx *ctx, const Expression *expr);
bool s390_emit_call_io(S390Ctx *ctx, const Expression *expr);
bool s390_emit_call_text(S390Ctx *ctx, const Expression *expr, const char *nm);
bool s390_emit_call_fs(S390Ctx *ctx, const Expression *expr);
bool s390_emit_call_futex(S390Ctx *ctx, const Expression *expr, const char *nm);
bool s390_emit_call_sys(S390Ctx *ctx, const Expression *expr);
void s390_emit_call(S390Ctx *ctx, const Expression *expr);
void s390_emit_decl(S390Ctx *ctx, const Statement *stmt);
void s390_emit_assign(S390Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void s390_emit_stmt(S390Ctx *ctx, const Statement *stmt);
bool s390_skip_builtin(const Function *fn);
void s390_emit_function(S390Ctx *ctx, const Function *fn, int label);
TextBuffer s390_emit_library(S390Ctx *ctx, bool object, const char *shared_name, int *fn_ends);
TextBuffer s390_emit_executable(S390Ctx *ctx);
