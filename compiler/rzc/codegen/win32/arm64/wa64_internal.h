#pragma once

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "codegen/win32/win32.h"
#include "common/arena.h"

enum {
    WA64_TEXT_RVA = 0x1000u,
    WA64_FILE_ALIGN = 0x200u,
    WA64_SECT_ALIGN = 0x1000u,
};

#define WA64_IMAGE_BASE 0x0000000140000000ULL

typedef enum {
    WA64_FIX_BL,
    WA64_FIX_B,
    WA64_FIX_BCOND,
    WA64_FIX_ADR_RDATA,
    WA64_FIX_ADR_DATA,
    WA64_FIX_IAT_LOAD,
    WA64_FIX_ADR_CODE,
} WA64FixKind;

typedef struct {
    WA64FixKind kind;
    uint32_t code_offset;
    uint32_t target;
    uint8_t reg;
    uint8_t cc;
} WA64Fixup;

typedef struct {
    const Symbol *symbol;
    int32_t offset;
    bool is_slice;
} WA64Var;

typedef struct {
    const Function *function;
    int label;
} WA64Func;

typedef struct {
    const GlobalVariable *global;
    uint32_t offset;
} WA64Global;

typedef struct {
    int break_label;
    int continue_label;
} WA64Loop;

typedef struct {
    const Program *program;
    TextBuffer code;
    TextBuffer rdata;
    TextBuffer data;
    WA64Fixup *fixups;
    int fix_count;
    int fix_cap;
    int32_t *labels;
    int label_count;
    int label_cap;
    WA64Func *funcs;
    int func_count;
    WA64Global *globals;
    int global_count;
    const Function *cur_fn;
    WA64Var *vars;
    int var_count;
    int var_cap;
    int32_t frame_size;
    int epilogue_label;
    WA64Loop loops[64];
    int loop_depth;
    int rt_write;
    int rt_strlen;
    int rt_write_cstr;
    int rt_write_i64;
    int rt_alloc;
    int rt_free;
    int rt_parse_args;
    int rt_getenv;
    int rt_getwd;
    int rt_write_file;
    int rt_read_file;
    bool has_error;
} WA64Ctx;

typedef struct {
    TextBuffer idata;
    uint32_t idt_size;
    uint32_t iat_off;
    uint32_t rdata_payload_off;
    uint32_t exp_rva;
    uint32_t exp_size;
} WA64IdataLayout;

void wa64_b1(TextBuffer *b, uint8_t v);
void wa64_b2(TextBuffer *b, uint16_t v);
void wa64_b4(TextBuffer *b, uint32_t v);
void wa64_b8(TextBuffer *b, uint64_t v);
void wa64_put4(char *dst, uint32_t v);
void wa64_put8(char *dst, uint64_t v);
uint32_t wa64_align_up(uint32_t v, uint32_t a);

int wa64_new_label(WA64Ctx *ctx);
void wa64_bind_label(WA64Ctx *ctx, int id);
void wa64_add_fixup(WA64Ctx *ctx, WA64Fixup f);
uint32_t wa64_add_cstr(WA64Ctx *ctx, const char *s, size_t len);
uint32_t wa64_add_rdata8(WA64Ctx *ctx, const void *bytes);

void wa64_mov_imm(TextBuffer *c, uint8_t rd, uint64_t val);
void wa64_push_x0(TextBuffer *c);
void wa64_pop_x1(TextBuffer *c);
void wa64_pop_x0(TextBuffer *c);
void wa64_push_d0(TextBuffer *c);
void wa64_pop_d1(TextBuffer *c);
void wa64_call_iat(WA64Ctx *ctx, uint32_t slot);
void wa64_adr_rdata(WA64Ctx *ctx, uint8_t rd, uint32_t off);
void wa64_adr_data(WA64Ctx *ctx, uint8_t rd, uint32_t off);
void wa64_bl(WA64Ctx *ctx, int lbl);
void wa64_b(WA64Ctx *ctx, int lbl);
void wa64_bcond(WA64Ctx *ctx, uint8_t cc, int lbl);
void wa64_sub_fp(TextBuffer *c, uint8_t rd, int32_t off);
void wa64_load_x0(TextBuffer *c, ValueType t);
void wa64_store_x1(TextBuffer *c, ValueType t);

bool wa64_is_slice(const Shape *s);
WA64Var *wa64_find_var(WA64Ctx *ctx, const Symbol *sym);
int wa64_find_fn_label(const WA64Ctx *ctx, const Function *fn);
uint32_t wa64_find_glob_off(const WA64Ctx *ctx, const GlobalVariable *g);
void wa64_add_var(WA64Ctx *ctx, WA64Var v);

void wa64_emit_rt_io(WA64Ctx *ctx);
void wa64_emit_rt_mem(WA64Ctx *ctx);
void wa64_emit_rt_file(WA64Ctx *ctx);

void wa64_emit_cast(WA64Ctx *ctx, ValueType from, ValueType to);
void wa64_emit_addr(WA64Ctx *ctx, const Expression *expr);
void wa64_emit_binary(WA64Ctx *ctx, const Expression *expr);
void wa64_emit_expr(WA64Ctx *ctx, const Expression *expr);

bool wa64_emit_call_fs(WA64Ctx *ctx, const Expression *expr);
bool wa64_emit_call_sys(WA64Ctx *ctx, const Expression *expr);
void wa64_emit_call(WA64Ctx *ctx, const Expression *expr);

void wa64_emit_init_agg(WA64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init);
void wa64_emit_assign(WA64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs);
void wa64_emit_stmt(WA64Ctx *ctx, const Statement *stmt);

bool wa64_skip_builtin(const Function *fn);
void wa64_emit_function(WA64Ctx *ctx, const Function *fn, int label);

WA64IdataLayout wa64_build_idata(const WA64Ctx *ctx, uint32_t rdata_rva, const char *dll_name);
void wa64_apply_fixups(WA64Ctx *ctx, uint32_t rdata_rva, uint32_t data_rva, const WA64IdataLayout *il);
TextBuffer wa64_write_pe(const WA64Ctx *ctx, const WA64IdataLayout *il, const char *dll_name, uint32_t text_vsize, uint32_t text_fsize, uint32_t rdata_rva);
