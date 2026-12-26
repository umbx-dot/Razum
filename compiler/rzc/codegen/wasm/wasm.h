#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

enum {
    WASM_I32 = 0x7F,
    WASM_I64 = 0x7E,
    WASM_F32 = 0x7D,
    WASM_F64 = 0x7C,
    WASM_VOID = 0x40,
};

enum {
    WASM_FN_FD_WRITE = 0,
    WASM_FN_PROC_EXIT = 1,
    WASM_FN_ARGS_SIZES_GET = 2,
    WASM_FN_ARGS_GET = 3,
    WASM_FN_CLOCK_TIME_GET = 4,
    WASM_FN_FD_READ = 5,
    WASM_FN_ENVIRON_SIZES_GET = 6,
    WASM_FN_ENVIRON_GET = 7,
    WASM_FN_PATH_OPEN = 8,
    WASM_FN_FD_CLOSE = 9,
    WASM_FN_PATH_MKDIR = 10,
    WASM_FN_PATH_UNLINK = 11,
    WASM_FN_PATH_RMDIR = 12,
    WASM_FN_PATH_RENAME = 13,
    WASM_FN_PATH_FILESTAT = 14,
    WASM_IMPORT_COUNT = 15,
    WASM_FN_WRITE = 15,
    WASM_FN_STRLEN = 16,
    WASM_FN_WRITE_CSTR = 17,
    WASM_FN_WRITE_I64 = 18,
    WASM_FN_WRITE_U64 = 19,
    WASM_FN_WRITE_F64 = 20,
    WASM_FN_ALLOC = 21,
    WASM_FN_CLOCK_NS = 22,
    WASM_FN_GETENV = 23,
    WASM_FN_WRITE_FILE = 24,
    WASM_FN_READ_FILE = 25,
    WASM_FN_STAT_KIND = 26,
    WASM_FN_USER_BASE = 27,
};

enum {
    WASM_GLOBAL_SP = 0,
    WASM_GLOBAL_HEAP = 1,
};

enum {
    WASM_STACK_TOP = 65536,
    WASM_DATA_BASE = 65536,
};

typedef struct {
    const Symbol *symbol;
    uint32_t local_index;
    uint32_t extra_index;
    int32_t stack_offset;
    uint8_t val_type;
    bool on_stack;
    bool is_slice;
} WasmVar;

typedef struct {
    const GlobalVariable *global;
    uint32_t address;
} WasmGlobalSlot;

typedef struct {
    const Function *function;
    uint32_t func_index;
    uint32_t type_index;
} WasmFuncSlot;

typedef struct {
    int break_depth;
    int continue_depth;
} WasmLoop;

typedef struct {
    const Program *program;
    TextBuffer data;
    WasmGlobalSlot *globals;
    int global_count;
    WasmFuncSlot *funcs;
    int func_count;
    const Function *current_function;
    WasmVar *vars;
    int var_count;
    int var_cap;
    uint8_t *local_types;
    int local_count;
    int local_cap;
    int param_slot_count;
    int32_t frame_size;
    uint32_t frame_base_local;
    WasmLoop loops[64];
    int loop_depth;
    int block_depth;
    bool has_error;
} WasmContext;

void wasm_byte(TextBuffer *buf, uint8_t b);
void wasm_u32(TextBuffer *buf, uint32_t v);
void wasm_s32(TextBuffer *buf, int32_t v);
void wasm_s64(TextBuffer *buf, int64_t v);
void wasm_f32(TextBuffer *buf, float v);
void wasm_f64(TextBuffer *buf, double v);
void wasm_str(TextBuffer *buf, const char *s);
void wasm_section(TextBuffer *out, uint8_t id, const TextBuffer *payload);

uint8_t wasm_val_type(ValueType t);
bool wasm_is_unsigned_type(ValueType t);
bool wasm_is_slice_shape(const Shape *s);
uint32_t wasm_add_data(WasmContext *ctx, const void *bytes, size_t len, uint32_t align);
uint32_t wasm_add_cstring(WasmContext *ctx, const char *bytes, size_t len);
uint32_t wasm_alloc_local(WasmContext *ctx, uint8_t val_type);
void wasm_add_var(WasmContext *ctx, WasmVar var);
WasmVar *wasm_find_var(WasmContext *ctx, const Symbol *sym);
int wasm_find_func_index(const WasmContext *ctx, const Function *fn);
uint32_t wasm_find_global_addr(const WasmContext *ctx, const GlobalVariable *g);
void wasm_emit_func_body(TextBuffer *code_sec, const uint8_t *locals, int local_count, const TextBuffer *instrs);

void wasm_emit_rt_write(TextBuffer *code_sec);
void wasm_emit_rt_strlen(TextBuffer *code_sec);
void wasm_emit_rt_write_cstr(TextBuffer *code_sec);
void wasm_emit_rt_write_i64(TextBuffer *code_sec);
void wasm_emit_rt_write_u64(TextBuffer *code_sec);
void wasm_emit_rt_write_f64(TextBuffer *code_sec);
void wasm_emit_rt_alloc(TextBuffer *code_sec);
void wasm_emit_rt_clock_ns(TextBuffer *code_sec);
void wasm_emit_rt_getenv(TextBuffer *code_sec);
void wasm_emit_rt_write_file(TextBuffer *code_sec);
void wasm_emit_rt_read_file(TextBuffer *code_sec);
void wasm_emit_rt_stat_kind(TextBuffer *code_sec);
void wasm_emit_runtime_bodies(TextBuffer *code_sec);

void wasm_emit_type_section(WasmContext *ctx, bool has_main, TextBuffer *type_sec);
void wasm_emit_import_section(TextBuffer *import_sec);
void wasm_emit_start_body(const Function *main_fn, uint32_t main_idx, TextBuffer *code_sec);
bool wasm_skip_builtin(const Function *fn);
void wasm_emit_user_function(WasmContext *ctx, const Function *fn, TextBuffer *code_sec);

void wasm_emit_load(TextBuffer *code, ValueType t, uint32_t offset);
void wasm_emit_store(TextBuffer *code, ValueType t, uint32_t offset);
void wasm_emit_cast(TextBuffer *code, ValueType from, ValueType to);
void wasm_emit_binary_op(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_unary_op(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_print_value(WasmContext *ctx, TextBuffer *code, const Expression *arg, uint32_t fd);
void wasm_emit_write_lit(WasmContext *ctx, TextBuffer *code, uint32_t fd, const char *s, size_t len);
bool wasm_emit_os_call(WasmContext *ctx, TextBuffer *code, const Expression *expr);
bool wasm_emit_sys_call(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_call(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_expr(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_addr(WasmContext *ctx, TextBuffer *code, const Expression *expr);
void wasm_emit_slice(WasmContext *ctx, TextBuffer *code, const Expression *expr);

void wasm_emit_init_aggregate(WasmContext *ctx, TextBuffer *code, uint32_t dst_addr_local, int32_t base_offset,
                              const Shape *shape, const Expression *init);
void wasm_emit_assign(WasmContext *ctx, TextBuffer *code, const Expression *target, Operator op, const Expression *rhs);
void wasm_emit_inc_dec(WasmContext *ctx, TextBuffer *code, const Expression *target, bool is_inc);
void wasm_emit_while(WasmContext *ctx, TextBuffer *code, const Statement *stmt);
void wasm_emit_do(WasmContext *ctx, TextBuffer *code, const Statement *stmt);
void wasm_emit_for(WasmContext *ctx, TextBuffer *code, const Statement *stmt);
void wasm_emit_switch(WasmContext *ctx, TextBuffer *code, const Statement *stmt);
void wasm_emit_stmt(WasmContext *ctx, TextBuffer *code, const Statement *stmt);
void wasm_emit_epilogue(WasmContext *ctx, TextBuffer *code);

TextBuffer emit_wasm_program(const Program *program);
