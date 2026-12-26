#include "codegen/wasm/wasm.h"

#include <string.h>

bool wasm_emit_os_call(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    if (expr->call.name == NULL) {
        return false;
    }
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;

    if (strcmp(name, "os__Exit") == 0 && argc == 1) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, 0);
        wasm_emit_expr(ctx, code, arg);
        wasm_emit_cast(code, arg->type, TYPE_INT);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_PROC_EXIT);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        wasm_byte(code, 0x42);
        wasm_s64(code, 1);
        wasm_emit_cast(code, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && argc == 1) {
        uint32_t empty = wasm_add_cstring(ctx, "", 0);
        uint32_t res = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_GETENV);
        wasm_byte(code, 0x22); wasm_u32(code, res);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x20); wasm_u32(code, res);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)empty);
        wasm_byte(code, 0x0B);
        return true;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) && argc == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        uint32_t err_str = wasm_add_cstring(ctx, "cannot write file", 17);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 1));
        wasm_byte(code, 0x41); wasm_s32(code, append ? 1 : 0);
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_WRITE_FILE);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)err_str);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41); wasm_s32(code, 0);
        wasm_byte(code, 0x0B);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && argc == 2) {
        uint32_t empty = wasm_add_cstring(ctx, "", 0);
        uint32_t err_str = wasm_add_cstring(ctx, "cannot read file", 16);
        uint32_t buf_loc = wasm_alloc_local(ctx, WASM_I32);
        uint32_t err_ptr = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_READ_FILE);
        wasm_byte(code, 0x21); wasm_u32(code, buf_loc);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 1));
        wasm_byte(code, 0x21); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x20); wasm_u32(code, buf_loc);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x20); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x41); wasm_s32(code, 0);
        wasm_byte(code, 0x36); wasm_u32(code, 2); wasm_u32(code, 0);
        wasm_byte(code, 0x20); wasm_u32(code, buf_loc);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x20); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)err_str);
        wasm_byte(code, 0x36); wasm_u32(code, 2); wasm_u32(code, 0);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)empty);
        wasm_byte(code, 0x0B);
        return true;
    }
    if ((strcmp(name, "os__Exists") == 0 || strcmp(name, "os__IsDir") == 0 ||
         strcmp(name, "os__IsFile") == 0) && argc == 1) {
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_STAT_KIND);
        if (strcmp(name, "os__IsDir") == 0) {
            wasm_byte(code, 0x41); wasm_s32(code, 3);
            wasm_byte(code, 0x46);
        } else if (strcmp(name, "os__IsFile") == 0) {
            wasm_byte(code, 0x41); wasm_s32(code, 4);
            wasm_byte(code, 0x46);
        } else {
            wasm_byte(code, 0x41); wasm_s32(code, 0);
            wasm_byte(code, 0x47);
        }
        return true;
    }
    if (strcmp(name, "os__FileSize") == 0 && argc == 2) {
        uint32_t err_str = wasm_add_cstring(ctx, "cannot stat file", 16);
        uint32_t kind_loc = wasm_alloc_local(ctx, WASM_I32);
        uint32_t err_ptr = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_STAT_KIND);
        wasm_byte(code, 0x21); wasm_u32(code, kind_loc);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 1));
        wasm_byte(code, 0x21); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x20); wasm_u32(code, kind_loc);
        wasm_byte(code, 0x41); wasm_s32(code, 4);
        wasm_byte(code, 0x46);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I64);
        wasm_byte(code, 0x20); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x41); wasm_s32(code, 0);
        wasm_byte(code, 0x36); wasm_u32(code, 2); wasm_u32(code, 0);
        wasm_byte(code, 0x41); wasm_s32(code, 320);
        wasm_byte(code, 0x29); wasm_u32(code, 3); wasm_u32(code, 0);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x20); wasm_u32(code, err_ptr);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)err_str);
        wasm_byte(code, 0x36); wasm_u32(code, 2); wasm_u32(code, 0);
        wasm_byte(code, 0x42); wasm_s64(code, -1);
        wasm_byte(code, 0x0B);
        wasm_emit_cast(code, TYPE_LONG, expr->type);
        return true;
    }
    return false;
}
