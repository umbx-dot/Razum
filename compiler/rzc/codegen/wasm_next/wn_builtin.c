#include "codegen/wasm_next/wn_internal.h"

#include <string.h>

void wn_emit_write_lit(WnCtx *ctx, TextBuffer *c, uint32_t fd, const char *s, size_t len) {
    uint32_t addr = wn_add_cstr(ctx, s, len);
    wn_i32_const(c, (int32_t)fd); wn_ptr_const(ctx, c, (int64_t)addr); wn_i64_const(c, (int64_t)len);
    wn_call_rt(ctx, c, WN_RT_WRITE);
}

void wn_emit_print_val(WnCtx *ctx, TextBuffer *c, const Expression *arg, uint32_t fd) {
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        wn_i32_const(c, (int32_t)fd);
        if (owned_string(arg->shape)) { wn_emit_addr(ctx, c, arg); wn_emit_load_ptr(ctx, c, 0); }
        else { wn_emit_expr(ctx, c, arg); }
        wn_call_rt(ctx, c, WN_RT_WRITE_CSTR);
    } else if (wn_is_slice(arg->shape) && arg->shape->element != NULL && arg->shape->element->kind == TYPE_CHAR) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx)), ll = wn_alloc_local(ctx, WN_I64);
        wn_emit_slice(ctx, c, arg); wn_set(c, ll); wn_set(c, pl);
        wn_i32_const(c, (int32_t)fd); wn_get(c, pl); wn_get(c, ll); wn_call_rt(ctx, c, WN_RT_WRITE);
    } else if (arg->type == TYPE_CHAR) {
        wn_ptr_const(ctx, c, 128); wn_emit_expr(ctx, c, arg); wn_byte(c, 0x3A); wn_memarg(ctx, c, 0, 0);
        wn_i32_const(c, (int32_t)fd); wn_ptr_const(ctx, c, 128); wn_i64_const(c, 1); wn_call_rt(ctx, c, WN_RT_WRITE);
    } else if (arg->type == TYPE_BOOL) {
        wn_emit_expr(ctx, c, arg);
        wn_byte(c, 0x04); wn_byte(c, WN_VOID); wn_emit_write_lit(ctx, c, fd, "true", 4);
        wn_byte(c, 0x05); wn_emit_write_lit(ctx, c, fd, "false", 5); wn_byte(c, 0x0B);
    } else if (is_floating(arg->type)) {
        wn_i32_const(c, (int32_t)fd); wn_emit_expr(ctx, c, arg);
        wn_emit_cast(ctx, c, arg->type, TYPE_DOUBLE); wn_call_rt(ctx, c, WN_RT_WRITE_F64);
    } else if (arg->type == TYPE_ULONG) {
        wn_i32_const(c, (int32_t)fd); wn_emit_expr(ctx, c, arg); wn_call_rt(ctx, c, WN_RT_WRITE_U64);
    } else {
        wn_i32_const(c, (int32_t)fd); wn_emit_expr(ctx, c, arg);
        wn_emit_cast(ctx, c, arg->type, TYPE_LONG); wn_call_rt(ctx, c, WN_RT_WRITE_I64);
    }
}

static bool emit_os_fs(WnCtx *ctx, TextBuffer *c, const char *n, const Expression *expr) {
    int argc = expr->call.arguments.count;
    if (strcmp(n, "os__WriteFile") == 0 || strcmp(n, "os__AppendFile") == 0) {
        uint32_t err = wn_add_cstr(ctx, "cannot write file", 17);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_i32_const(c, strcmp(n, "os__AppendFile") == 0 ? 1 : 0);
        wn_call_rt(ctx, c, WN_RT_WRITE_FILE);
        wn_byte(c, 0x04); wn_byte(c, wn_ptr_t(ctx));
        wn_ptr_const(ctx, c, (int64_t)err); wn_byte(c, 0x05); wn_ptr_const(ctx, c, 0); wn_byte(c, 0x0B);
        return true;
    }
    if (strcmp(n, "os__ReadFile") == 0 && argc == 2) {
        uint32_t empty = wn_add_cstr(ctx, "", 0), err = wn_add_cstr(ctx, "cannot read file", 16);
        uint32_t bl = wn_alloc_local(ctx, wn_ptr_t(ctx)), el = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_READ_FILE); wn_set(c, bl);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)); wn_set(c, el);
        wn_get(c, bl); wn_byte(c, 0x04); wn_byte(c, wn_ptr_t(ctx));
        wn_get(c, el); wn_ptr_const(ctx, c, 0); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_get(c, bl); wn_byte(c, 0x05);
        wn_get(c, el); wn_ptr_const(ctx, c, (int64_t)err); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_ptr_const(ctx, c, (int64_t)empty); wn_byte(c, 0x0B);
        return true;
    }
    if ((strcmp(n, "os__Exists") == 0 || strcmp(n, "os__IsDir") == 0 || strcmp(n, "os__IsFile") == 0) && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_STAT_KIND);
        if (strcmp(n, "os__IsDir") == 0) { wn_i32_const(c, 3); wn_byte(c, 0x46); }
        else if (strcmp(n, "os__IsFile") == 0) { wn_i32_const(c, 4); wn_byte(c, 0x46); }
        else { wn_i32_const(c, 0); wn_byte(c, 0x47); }
        return true;
    }
    if (strcmp(n, "os__FileSize") == 0 && argc == 2) {
        uint32_t err = wn_add_cstr(ctx, "cannot stat file", 16);
        uint32_t kl = wn_alloc_local(ctx, WN_I32), el = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_STAT_KIND); wn_set(c, kl);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)); wn_set(c, el);
        wn_get(c, kl); wn_i32_const(c, 4); wn_byte(c, 0x46);
        wn_byte(c, 0x04); wn_byte(c, WN_I64);
        wn_get(c, el); wn_ptr_const(ctx, c, 0); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_ptr_const(ctx, c, 352); wn_byte(c, 0x29); wn_memarg(ctx, c, 3, 0);
        wn_byte(c, 0x05);
        wn_get(c, el); wn_ptr_const(ctx, c, (int64_t)err); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_i64_const(c, -1); wn_byte(c, 0x0B);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(n, "os__Getwd") == 0 && argc == 1) {
        uint32_t dot = wn_add_cstr(ctx, ".", 1);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_ptr_const(ctx, c, 0); wn_emit_store(ctx, c, TYPE_POINTER, 0);
        wn_ptr_const(ctx, c, (int64_t)dot);
        return true;
    }
    if (strcmp(n, "os__Mkdir") == 0 || strcmp(n, "os__MkdirAll") == 0 || strcmp(n, "os__Remove") == 0 ||
        strcmp(n, "os__RemoveDir") == 0 || strcmp(n, "os__Rename") == 0 || strcmp(n, "os__Chdir") == 0) {
        wn_ptr_const(ctx, c, 0); return true;
    }
    return false;
}

bool wn_emit_builtin(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    if (expr->call.is_free) { return true; }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            wn_emit_print_val(ctx, c, LIST_AT(expr->call.arguments, Expression, i), 1);
        }
        if (nl) { wn_emit_write_lit(ctx, c, 1, "\n", 1); }
        return true;
    }
    const char *n = expr->call.name;
    if (n == NULL) { return false; }
    int argc = expr->call.arguments.count;
    if ((strcmp(n, "system_call") == 0 || strcmp(n, "system_call6") == 0) && argc >= 1) {
        for (int i = 0; i < 7; i++) {
            if (i < argc) {
                const Expression *a = LIST_AT(expr->call.arguments, Expression, i);
                wn_emit_expr(ctx, c, a); wn_emit_cast(ctx, c, a->type, TYPE_LONG);
            } else { wn_i64_const(c, 0); }
        }
        wn_call_rt(ctx, c, WN_RT_SYSCALL); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true;
    }
    if (strcmp(n, "os__Exit") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_INT);
        wn_call_imp(c, ctx->is_wasip2 ? WN_P2_EXIT : WN_P1_PROC_EXIT); return true;
    }
    if (strcmp(n, "os__Getpid") == 0) { wn_i64_const(c, 1); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true; }
    if (strcmp(n, "os__Getenv") == 0 && argc == 1) {
        uint32_t empty = wn_add_cstr(ctx, "", 0), rl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_GETENV); wn_tee(c, rl);
        wn_byte(c, 0x04); wn_byte(c, wn_ptr_t(ctx));
        wn_get(c, rl); wn_byte(c, 0x05); wn_ptr_const(ctx, c, (int64_t)empty); wn_byte(c, 0x0B); return true;
    }
    if (strcmp(n, "__rz_panic") == 0 && argc == 1) {
        wn_emit_write_lit(ctx, c, 2, "panic: ", 7);
        wn_emit_print_val(ctx, c, LIST_AT(expr->call.arguments, Expression, 0), 2);
        wn_emit_write_lit(ctx, c, 2, "\n", 1); wn_i32_const(c, 2);
        wn_call_imp(c, ctx->is_wasip2 ? WN_P2_EXIT : WN_P1_PROC_EXIT); return true;
    }
    if (strcmp(n, "time__NowMonotonicNs") == 0 || strcmp(n, "time_monotonic_ns") == 0) {
        wn_i32_const(c, 1); wn_call_rt(ctx, c, WN_RT_CLOCK_NS); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true;
    }
    if (strcmp(n, "time__NowUnixMs") == 0) {
        wn_i32_const(c, 0); wn_call_rt(ctx, c, WN_RT_CLOCK_NS);
        wn_i64_const(c, 1000000); wn_byte(c, 0x7F); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true;
    }
    if (strcmp(n, "time__Sleep") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        if (ctx->is_wasip2) {
            wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_LONG);
            wn_i64_const(c, 1000000); wn_byte(c, 0x7E);
            wn_call_imp(c, WN_P2_MONO_SUB); wn_call_imp(c, WN_P2_POLL_BLOCK);
        } else { wn_byte(c, 0x1A); }
        return true;
    }
    if (strcmp(n, "linux_read_clock") == 0 && argc == 2) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)); wn_byte(c, 0x1A);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_i64_const(c, 0); wn_byte(c, 0x37); wn_memarg(ctx, c, 3, 0);
        wn_i64_const(c, 0); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true;
    }
    if (strcmp(n, "environment_entries") == 0) { wn_ptr_const(ctx, c, 0); return true; }
    if ((strcmp(n, "sqrt") == 0 || strcmp(n, "floor") == 0 || strcmp(n, "ceil") == 0 || strcmp(n, "trunc") == 0) && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        wn_byte(c, strcmp(n, "sqrt") == 0 ? 0x9F : strcmp(n, "floor") == 0 ? 0x9C : strcmp(n, "ceil") == 0 ? 0x9B : 0x9D);
        return true;
    }
    return emit_os_fs(ctx, c, n, expr);
}
