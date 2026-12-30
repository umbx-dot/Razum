#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "syntax/syntax.h"

enum {
    WN_I32 = 0x7F,
    WN_I64 = 0x7E,
    WN_F32 = 0x7D,
    WN_F64 = 0x7C,
    WN_VOID = 0x40,
};

enum {
    WN_GLOBAL_SP = 0,
    WN_GLOBAL_HEAP = 1,
    WN_STACK_TOP = 1048576,
    WN_DATA_BASE = 1048576,
};

enum {
    WN_P1_FD_WRITE = 0,
    WN_P1_PROC_EXIT,
    WN_P1_ARGS_SIZES_GET,
    WN_P1_ARGS_GET,
    WN_P1_CLOCK_TIME_GET,
    WN_P1_FD_READ,
    WN_P1_ENVIRON_SIZES_GET,
    WN_P1_ENVIRON_GET,
    WN_P1_PATH_OPEN,
    WN_P1_FD_CLOSE,
    WN_P1_PATH_MKDIR,
    WN_P1_PATH_UNLINK,
    WN_P1_PATH_RMDIR,
    WN_P1_PATH_RENAME,
    WN_P1_PATH_FILESTAT,
    WN_P1_COUNT,
};

enum {
    WN_P2_GET_STDOUT = 0,
    WN_P2_GET_STDERR,
    WN_P2_GET_STDIN,
    WN_P2_EXIT,
    WN_P2_GET_ENV,
    WN_P2_GET_ARGS,
    WN_P2_OUT_WRITE,
    WN_P2_IN_READ,
    WN_P2_OUT_DROP,
    WN_P2_IN_DROP,
    WN_P2_WALL_NOW,
    WN_P2_MONO_NOW,
    WN_P2_MONO_SUB,
    WN_P2_RANDOM_BYTES,
    WN_P2_GET_DIRS,
    WN_P2_FS_OPEN,
    WN_P2_FS_STAT,
    WN_P2_FS_READ,
    WN_P2_FS_WRITE,
    WN_P2_FS_MKDIR,
    WN_P2_FS_UNLINK,
    WN_P2_FS_RMDIR,
    WN_P2_FS_RENAME,
    WN_P2_NET_INST,
    WN_P2_TCP_NEW,
    WN_P2_TCP_START_BIND,
    WN_P2_TCP_FINISH_BIND,
    WN_P2_TCP_START_LISTEN,
    WN_P2_TCP_FINISH_LISTEN,
    WN_P2_TCP_ACCEPT,
    WN_P2_TCP_START_CONN,
    WN_P2_TCP_FINISH_CONN,
    WN_P2_UDP_NEW,
    WN_P2_RESOLVE,
    WN_P2_POLL_BLOCK,
    WN_P2_COUNT,
};

enum {
    WN_RT_ALLOC = 0,
    WN_RT_STRLEN,
    WN_RT_MEMCPY,
    WN_RT_MEMSET,
    WN_RT_STRCMP,
    WN_RT_FIND_CHAR,
    WN_RT_FIND_BYTE,
    WN_RT_JSON_ASCII_END,
    WN_RT_WRITE,
    WN_RT_WRITE_CSTR,
    WN_RT_WRITE_I64,
    WN_RT_WRITE_U64,
    WN_RT_WRITE_F64,
    WN_RT_READ_BYTE,
    WN_RT_READ_INPUT,
    WN_RT_READ_INT,
    WN_RT_READ_DOUBLE,
    WN_RT_CLOCK_NS,
    WN_RT_TEXT_COPY,
    WN_RT_TEXT_CONCAT,
    WN_RT_INT_TO_TEXT,
    WN_RT_ULONG_TO_TEXT,
    WN_RT_DOUBLE_TO_TEXT,
    WN_RT_PARSE_INT,
    WN_RT_PARSE_DOUBLE,
    WN_RT_GETENV,
    WN_RT_WRITE_FILE,
    WN_RT_READ_FILE,
    WN_RT_STAT_KIND,
    WN_RT_SYSCALL,
    WN_RT_COUNT,
};

typedef struct {
    const Symbol *symbol;
    uint32_t local_index;
    uint32_t extra_index;
    int32_t stack_offset;
    uint8_t val_type;
    bool on_stack;
    bool is_slice;
    bool is_ref;
} WnVar;

typedef struct {
    const GlobalVariable *global;
    uint32_t address;
} WnGlobal;

typedef struct {
    const Function *function;
    uint32_t func_index;
    uint32_t type_index;
    uint32_t table_index;
} WnFunc;

typedef struct {
    int break_depth;
    int continue_depth;
} WnLoop;

typedef struct {
    uint8_t params[64];
    uint32_t param_count;
    uint8_t rets[4];
    uint32_t ret_count;
} WnSig;

typedef struct {
    const Program *program;
    bool is_wasm64;
    bool is_wasip2;
    uint32_t import_count;
    uint32_t rt_base;
    uint32_t user_base;
    uint32_t start_fn_idx;
    uint32_t cabi_fn_idx;
    uint32_t extra_type_base;
    TextBuffer data;
    WnGlobal *globals;
    int global_count;
    WnFunc *funcs;
    int func_count;
    WnSig *extra_sigs;
    int extra_sig_count;
    int extra_sig_cap;
    const Function *cur_fn;
    WnVar *vars;
    int var_count;
    int var_cap;
    uint8_t *local_types;
    int local_count;
    int local_cap;
    int param_slot_count;
    int32_t frame_size;
    int32_t sret_base;
    int32_t sret_cursor;
    int32_t sret_end;
    uint32_t frame_base_local;
    uint32_t sret_local;
    const Statement *defers[64];
    int defer_count;
    WnLoop loops[64];
    int loop_depth;
    int block_depth;
    bool has_error;
} WnCtx;

TextBuffer emit_wasm64_program(const Program *program);
TextBuffer emit_wasip2_program(const Program *program);
