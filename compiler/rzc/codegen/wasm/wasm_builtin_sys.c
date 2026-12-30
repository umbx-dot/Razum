#include "codegen/wasm/wasm.h"

#include <string.h>

bool wasm_emit_sys_call(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    if (expr->call.name == NULL) {
        return false;
    }
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;

    if ((strcmp(name, "os__Mkdir") == 0 || strcmp(name, "os__MkdirAll") == 0 ||
         strcmp(name, "os__Remove") == 0 || strcmp(name, "os__RemoveDir") == 0) && argc == 1) {
        uint32_t fn_id = strcmp(name, "os__Remove") == 0 ? WASM_FN_PATH_UNLINK :
                         strcmp(name, "os__RemoveDir") == 0 ? WASM_FN_PATH_RMDIR : WASM_FN_PATH_MKDIR;
        uint32_t err_str = wasm_add_cstring(ctx, "filesystem operation failed", 27);
        uint32_t path_loc = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x21); wasm_u32(code, path_loc);
        wasm_byte(code, 0x41); wasm_s32(code, 3);
        wasm_byte(code, 0x20); wasm_u32(code, path_loc);
        wasm_byte(code, 0x20); wasm_u32(code, path_loc);
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_STRLEN);
        wasm_byte(code, 0x10); wasm_u32(code, fn_id);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)err_str);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41); wasm_s32(code, 0);
        wasm_byte(code, 0x0B);
        return true;
    }
    if (strcmp(name, "os__Rename") == 0 && argc == 2) {
        uint32_t err_str = wasm_add_cstring(ctx, "cannot rename path", 18);
        uint32_t p1 = wasm_alloc_local(ctx, WASM_I32);
        uint32_t p2 = wasm_alloc_local(ctx, WASM_I32);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x21); wasm_u32(code, p1);
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 1));
        wasm_byte(code, 0x21); wasm_u32(code, p2);
        wasm_byte(code, 0x41); wasm_s32(code, 3);
        wasm_byte(code, 0x20); wasm_u32(code, p1);
        wasm_byte(code, 0x20); wasm_u32(code, p1);
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_STRLEN);
        wasm_byte(code, 0x41); wasm_s32(code, 3);
        wasm_byte(code, 0x20); wasm_u32(code, p2);
        wasm_byte(code, 0x20); wasm_u32(code, p2);
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_STRLEN);
        wasm_byte(code, 0x10); wasm_u32(code, WASM_FN_PATH_RENAME);
        wasm_byte(code, 0x04); wasm_byte(code, WASM_I32);
        wasm_byte(code, 0x41); wasm_s32(code, (int32_t)err_str);
        wasm_byte(code, 0x05);
        wasm_byte(code, 0x41); wasm_s32(code, 0);
        wasm_byte(code, 0x0B);
        return true;
    }
    if (strcmp(name, "time__NowMonotonicNs") == 0 || strcmp(name, "time_monotonic_ns") == 0) {
        wasm_byte(code, 0x41);
        wasm_s32(code, 1);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_CLOCK_NS);
        wasm_emit_cast(code, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0) {
        wasm_byte(code, 0x41);
        wasm_s32(code, 0);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_CLOCK_NS);
        wasm_byte(code, 0x42);
        wasm_s64(code, 1000000);
        wasm_byte(code, 0x7F);
        wasm_emit_cast(code, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && argc == 1) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, 0);
        uint32_t deadline = wasm_alloc_local(ctx, WASM_I64);
        wasm_byte(code, 0x41);
        wasm_s32(code, 1);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_CLOCK_NS);
        wasm_emit_expr(ctx, code, arg);
        wasm_emit_cast(code, arg->type, TYPE_LONG);
        wasm_byte(code, 0x42);
        wasm_s64(code, 1000000);
        wasm_byte(code, 0x7E);
        wasm_byte(code, 0x7C);
        wasm_byte(code, 0x21);
        wasm_u32(code, deadline);
        wasm_byte(code, 0x03);
        wasm_byte(code, WASM_VOID);
        wasm_byte(code, 0x41);
        wasm_s32(code, 1);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_CLOCK_NS);
        wasm_byte(code, 0x20);
        wasm_u32(code, deadline);
        wasm_byte(code, 0x53);
        wasm_byte(code, 0x0D);
        wasm_u32(code, 0);
        wasm_byte(code, 0x0B);
        return true;
    }
    if (strcmp(name, "__rz_panic") == 0 && argc == 1) {
        wasm_emit_write_lit(ctx, code, 2, "panic: ", 7);
        wasm_emit_print_value(ctx, code, LIST_AT(expr->call.arguments, Expression, 0), 2);
        wasm_emit_write_lit(ctx, code, 2, "\n", 1);
        wasm_byte(code, 0x41);
        wasm_s32(code, 2);
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_PROC_EXIT);
        return true;
    }
    if (strcmp(name, "length") == 0 && argc == 1) {
        wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, 0));
        wasm_byte(code, 0x10);
        wasm_u32(code, WASM_FN_STRLEN);
        wasm_emit_cast(code, TYPE_INT, expr->type);
        return true;
    }
    if (strcmp(name, "sqrt") == 0 && argc == 1) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, 0);
        wasm_emit_expr(ctx, code, arg);
        wasm_emit_cast(code, arg->type, TYPE_DOUBLE);
        wasm_byte(code, 0x9F);
        return true;
    }
    return false;
}

void wasm_emit_call(WasmContext *ctx, TextBuffer *code, const Expression *expr) {
    if (expr->call.is_free) {
        return;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            wasm_emit_expr(ctx, code, LIST_AT(expr->call.arguments, Expression, i));
        }
        return;
    }
    if (expr->call.is_print) {
        bool newline = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            wasm_emit_print_value(ctx, code, LIST_AT(expr->call.arguments, Expression, i), 1);
        }
        if (newline) {
            wasm_emit_write_lit(ctx, code, 1, "\n", 1);
        }
        return;
    }
    if (wasm_emit_os_call(ctx, code, expr) || wasm_emit_sys_call(ctx, code, expr)) {
        return;
    }
    const Function *target = expr->call.target;
    if (target == NULL) {
        ctx->has_error = true;
        return;
    }
    int fidx = wasm_find_func_index(ctx, target);
    if (fidx < 0) {
        ctx->has_error = true;
        return;
    }
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Parameter *param = LIST_AT(target->parameters, Parameter, i);
        if (wasm_is_slice_shape(param->shape)) {
            wasm_emit_slice(ctx, code, arg);
        } else if (param->type == TYPE_STRUCT) {
            if (arg->type == TYPE_POINTER) {
                wasm_emit_expr(ctx, code, arg);
            } else {
                wasm_emit_addr(ctx, code, arg);
            }
        } else {
            wasm_emit_expr(ctx, code, arg);
            wasm_emit_cast(code, arg->type, param->type);
        }
    }
    wasm_byte(code, 0x10);
    wasm_u32(code, (uint32_t)fidx);
}
