#pragma once

#include "codegen/wasm_next/wasm_next.h"

void wn_byte(TextBuffer *b, uint8_t v);
void wn_u32(TextBuffer *b, uint32_t v);
void wn_u64(TextBuffer *b, uint64_t v);
void wn_s32(TextBuffer *b, int32_t v);
void wn_s64(TextBuffer *b, int64_t v);
void wn_f32(TextBuffer *b, float v);
void wn_f64(TextBuffer *b, double v);
void wn_str(TextBuffer *b, const char *s);
void wn_section(TextBuffer *out, uint8_t id, const TextBuffer *payload);
void wn_sig(TextBuffer *s, uint32_t np, const uint8_t *p, uint32_t nr, const uint8_t *r);

uint8_t wn_ptr_t(const WnCtx *ctx);
uint8_t wn_val_t(const WnCtx *ctx, ValueType t);
bool wn_is_unsigned(ValueType t);
bool wn_is_ptr_type(ValueType t);
bool wn_is_slice(const Shape *s);
bool wn_is_sret(const Shape *s);
void wn_ptr_const(const WnCtx *ctx, TextBuffer *c, int64_t v);
void wn_i32_const(TextBuffer *c, int32_t v);
void wn_i64_const(TextBuffer *c, int64_t v);
void wn_zero_const(TextBuffer *c, uint8_t wt);
void wn_ptr_op(const WnCtx *ctx, TextBuffer *c, uint8_t op32, uint8_t op64);
void wn_to_ptr(const WnCtx *ctx, TextBuffer *c, ValueType from);
void wn_from_ptr(const WnCtx *ctx, TextBuffer *c, ValueType to);
void wn_memarg(const WnCtx *ctx, TextBuffer *c, uint32_t align, uint64_t offset);
void wn_call_rt(const WnCtx *ctx, TextBuffer *c, uint32_t rt_id);
void wn_call_imp(TextBuffer *c, uint32_t imp_id);
void wn_get(TextBuffer *c, uint32_t idx);
void wn_set(TextBuffer *c, uint32_t idx);
void wn_tee(TextBuffer *c, uint32_t idx);

uint32_t wn_add_data(WnCtx *ctx, const void *bytes, size_t len, uint32_t align);
uint32_t wn_add_cstr(WnCtx *ctx, const char *bytes, size_t len);
uint32_t wn_alloc_local(WnCtx *ctx, uint8_t wt);
void wn_add_var(WnCtx *ctx, WnVar v);
WnVar *wn_find_var(WnCtx *ctx, const Symbol *sym);
int wn_find_func_index(const WnCtx *ctx, const Function *fn);
uint32_t wn_find_table_index(const WnCtx *ctx, const Function *fn);
uint32_t wn_find_global_addr(const WnCtx *ctx, const GlobalVariable *g);
int32_t wn_alloc_sret_tmp(WnCtx *ctx, int32_t size);
uint32_t wn_intern_sig(WnCtx *ctx, const WnSig *sig);
void wn_emit_func_body(TextBuffer *code_sec, const uint8_t *locals, int count, const TextBuffer *instrs);
void wn_emit_load(const WnCtx *ctx, TextBuffer *c, ValueType t, uint64_t offset);
void wn_emit_store(const WnCtx *ctx, TextBuffer *c, ValueType t, uint64_t offset);
void wn_emit_load_ptr(const WnCtx *ctx, TextBuffer *c, uint64_t offset);
void wn_emit_store_ptr(const WnCtx *ctx, TextBuffer *c, uint64_t offset);
void wn_emit_cast(const WnCtx *ctx, TextBuffer *c, ValueType from, ValueType to);

bool wn_skip_builtin(const Function *fn);
void wn_emit_import_types(const WnCtx *ctx, TextBuffer *type_sec);
void wn_emit_imports(const WnCtx *ctx, TextBuffer *imp_sec);
void wn_emit_rt_types(const WnCtx *ctx, TextBuffer *type_sec);
void wn_emit_user_types(WnCtx *ctx, bool has_main, TextBuffer *type_sec);
void wn_emit_rt_bodies(const WnCtx *ctx, TextBuffer *code_sec);

void wn_rt_core(const WnCtx *ctx, TextBuffer *code_sec);
void wn_rt_io(const WnCtx *ctx, TextBuffer *code_sec);
void wn_rt_text(const WnCtx *ctx, TextBuffer *code_sec);
void wn_rt_fs(const WnCtx *ctx, TextBuffer *code_sec);
void wn_rt_net(const WnCtx *ctx, TextBuffer *code_sec);
void wn_rt_start_body(const WnCtx *ctx, const Function *main_fn, uint32_t main_idx, TextBuffer *code_sec);
void wn_rt_cabi_realloc(const WnCtx *ctx, TextBuffer *code_sec);

void wn_emit_expr(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_addr(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_slice(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_binary(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_unary(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_copy_bytes(WnCtx *ctx, TextBuffer *c, uint32_t dst_l, uint32_t src_l, int32_t size);
void wn_emit_zero_bytes(WnCtx *ctx, TextBuffer *c, uint32_t dst_l, int32_t size);
void wn_emit_call(WnCtx *ctx, TextBuffer *c, const Expression *expr);
bool wn_emit_call_into(WnCtx *ctx, TextBuffer *c, const Expression *expr, int32_t dst_off, bool dst_is_ptr);
void wn_emit_slice_call(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_append_call(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_map_lookup(WnCtx *ctx, TextBuffer *c, const Expression *expr);
bool wn_emit_builtin(WnCtx *ctx, TextBuffer *c, const Expression *expr);
bool wn_emit_builtin_lib(WnCtx *ctx, TextBuffer *c, const Expression *expr);
void wn_emit_print_val(WnCtx *ctx, TextBuffer *c, const Expression *arg, uint32_t fd);
void wn_emit_write_lit(WnCtx *ctx, TextBuffer *c, uint32_t fd, const char *s, size_t len);
void wn_emit_stmt(WnCtx *ctx, TextBuffer *c, const Statement *stmt);
void wn_emit_defers(WnCtx *ctx, TextBuffer *c);
void wn_emit_epilogue(const WnCtx *ctx, TextBuffer *c);
void wn_emit_assign(WnCtx *ctx, TextBuffer *c, const Expression *target, Operator op, const Expression *rhs);
void wn_emit_switch(WnCtx *ctx, TextBuffer *c, const Statement *stmt);
int32_t wn_scan_stmt_sret(const Statement *stmt);
void wn_emit_init_agg(WnCtx *ctx, TextBuffer *c, uint32_t base_l, int32_t off, const Shape *s, const Expression *init);
void wn_emit_global_init(WnCtx *ctx, uint32_t off, const Shape *s, const Expression *init);
void wn_emit_user_fn(WnCtx *ctx, const Function *fn, TextBuffer *code_sec);
