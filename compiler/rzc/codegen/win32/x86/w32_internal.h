#pragma once

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "codegen/win32/win32.h"
#include "common/arena.h"

enum {
    W32_IMAGE_BASE = 0x00400000u,
    W32_TEXT_RVA = 0x1000u,
    W32_FILE_ALIGN = 0x200u,
    W32_SECT_ALIGN = 0x1000u,
};

typedef enum {
    W32_FIX_REL32_LABEL,
    W32_FIX_RDATA_VA32,
    W32_FIX_DATA_VA32,
    W32_FIX_IAT_VA32,
    W32_FIX_CODE_VA32,
} W32FixKind;

typedef struct {
    W32FixKind kind;
    uint32_t code_offset;
    uint32_t target;
} W32Fixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    bool is_slice;
} W32Var;

typedef struct {
    const Function *function;
    int label;
} W32Func;

typedef struct {
    const GlobalVariable *global;
    uint32_t offset;
} W32Global;

typedef struct {
    int break_label;
    int continue_label;
} W32Loop;

typedef struct {
    const Program *program;
    TextBuffer code;
    TextBuffer rdata;
    TextBuffer data;
    W32Fixup *fixups;
    int fix_count;
    int fix_cap;
    int32_t *labels;
    int label_count;
    int label_cap;
    W32Func *funcs;
    int func_count;
    W32Global *globals;
    int global_count;
    const Function *cur_fn;
    W32Var *vars;
    int var_count;
    int var_cap;
    int32_t frame_size;
    int epilogue_label;
    W32Loop loops[64];
    int loop_depth;
    int rt_write;
    int rt_strlen;
    int rt_write_cstr;
    int rt_write_i32;
    int rt_write_u32;
    int rt_write_f64;
    int rt_alloc;
    int rt_free;
    int rt_parse_args;
    int rt_write_file;
    int rt_read_file;
    int rt_getenv;
    int rt_getwd;
    bool has_error;
} W32Ctx;

typedef struct {
    TextBuffer idata;
    uint32_t idt_size;
    uint32_t iat_off;
    uint32_t rdata_payload_off;
    uint32_t exp_rva;
    uint32_t exp_size;
} W32IdataLayout;

void w32_b1(TextBuffer *b, uint8_t v);
void w32_b2(TextBuffer *b, uint16_t v);
void w32_b4(TextBuffer *b, uint32_t v);
void w32_put4(char *dst, uint32_t v);
uint32_t w32_align_up(uint32_t v, uint32_t a);

int w32_new_label(W32Ctx *ctx);
void w32_bind_label(W32Ctx *ctx, int id);
void w32_add_fixup(W32Ctx *ctx, W32FixKind kind, uint32_t code_offset, uint32_t target);
uint32_t w32_add_rdata(W32Ctx *ctx, const void *bytes, size_t len);
uint32_t w32_add_cstr(W32Ctx *ctx, const char *s, size_t len);

void w32_call_iat(W32Ctx *ctx, uint32_t slot);
void w32_call_label(W32Ctx *ctx, int label);
void w32_jmp(W32Ctx *ctx, int label);
void w32_jcc(W32Ctx *ctx, uint8_t cc, int label);
void w32_mov_eax_rdata(W32Ctx *ctx, uint32_t off);
void w32_mov_eax_data(W32Ctx *ctx, uint32_t off);
void w32_mov_reg_imm32(TextBuffer *c, uint8_t reg, uint32_t v);
void w32_add_esp(TextBuffer *c, int32_t n);
void w32_sub_esp(TextBuffer *c, int32_t n);
void w32_lea_ebp(TextBuffer *c, uint8_t reg, int32_t disp);
void w32_load_from_eax(TextBuffer *c, ValueType t);
void w32_store_at_ecx(TextBuffer *c, ValueType t);

bool w32_is_slice(const Shape *s);
bool w32_is_unsigned(ValueType t);
W32Var *w32_find_var(W32Ctx *ctx, const Symbol *sym);
int w32_find_func_label(const W32Ctx *ctx, const Function *fn);
uint32_t w32_find_global_offset(const W32Ctx *ctx, const GlobalVariable *g);
void w32_add_var(W32Ctx *ctx, W32Var v);

void w32_emit_rt_io(W32Ctx *ctx);
void w32_emit_rt_f64(W32Ctx *ctx);
void w32_emit_rt_mem(W32Ctx *ctx);
void w32_emit_rt_file(W32Ctx *ctx);

void w32_emit_cast(W32Ctx *ctx, ValueType from, ValueType to);
void w32_emit_print_arg(W32Ctx *ctx, const Expression *arg, int32_t fd_id);
void w32_emit_slice_push(W32Ctx *ctx, const Expression *expr);

void w32_emit_addr(W32Ctx *ctx, const Expression *expr);
void w32_emit_binary(W32Ctx *ctx, const Expression *expr);
void w32_emit_expr(W32Ctx *ctx, const Expression *expr);

bool w32_emit_call_fs(W32Ctx *ctx, const Expression *expr);
bool w32_emit_call_sys(W32Ctx *ctx, const Expression *expr);
void w32_emit_call(W32Ctx *ctx, const Expression *expr);

void w32_emit_init_agg(W32Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void w32_emit_assign(W32Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void w32_emit_stmt(W32Ctx *ctx, const Statement *stmt);

bool w32_skip_builtin(const Function *fn);
void w32_emit_function(W32Ctx *ctx, const Function *fn, int label);

W32IdataLayout w32_build_idata(const W32Ctx *ctx, uint32_t rdata_rva, const char *dll_name);
void w32_apply_fixups(W32Ctx *ctx, uint32_t rdata_rva, uint32_t data_rva, const W32IdataLayout *il);
TextBuffer w32_write_pe(const W32Ctx *ctx, const W32IdataLayout *il, const char *dll_name, uint32_t text_vsize, uint32_t text_fsize, uint32_t rdata_rva);
