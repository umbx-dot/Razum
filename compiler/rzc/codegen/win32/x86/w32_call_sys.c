#include "codegen/win32/x86/w32_internal.h"

bool w32_emit_call_sys(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_EXIT_PROCESS);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        w32_call_iat(ctx, WIN_IAT_GET_CURRENT_PID);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_label(ctx, ctx->rt_getenv);
        w32_add_esp(c, 4);
        return true;
    }
    if (strcmp(name, "os__Getwd") == 0 && expr->call.arguments.count == 1) {
        w32_call_label(ctx, ctx->rt_getwd);
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x89); w32_b1(c, 0xC1);
        w32_b1(c, 0x58);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot get working directory", 28));
        w32_b1(c, 0x89); w32_b1(c, 0x01);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "", 0));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_b1(c, 0xC7); w32_b1(c, 0x01); w32_b4(c, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Chdir") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_SET_CUR_DIR);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot change directory", 23));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && expr->call.arguments.count == 2) {
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_call_iat(ctx, WIN_IAT_CREATE_THREAD);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        int gs_done = w32_new_label(ctx);
        w32_jcc(ctx, 4, gs_done);
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_CLOSE_HANDLE);
        w32_bind_label(ctx, gs_done);
        return true;
    }
    if ((strcmp(name, "wait_group_add") == 0 && expr->call.arguments.count == 2) ||
        (strcmp(name, "wait_group_done") == 0 && expr->call.arguments.count == 1)) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { w32_emit_addr(ctx, wg); } else { w32_emit_expr(ctx, wg); }
        w32_b1(c, 0x50);
        if (expr->call.arguments.count == 2) {
            w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        } else {
            w32_mov_reg_imm32(c, 0, (uint32_t)-1);
        }
        w32_b1(c, 0x59);
        w32_b1(c, 0xF0); w32_b1(c, 0x01); w32_b1(c, 0x01);
        return true;
    }
    if (strcmp(name, "wait_group_wait") == 0 && expr->call.arguments.count == 1) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { w32_emit_addr(ctx, wg); } else { w32_emit_expr(ctx, wg); }
        w32_b1(c, 0x50);
        int loop = w32_new_label(ctx);
        int done = w32_new_label(ctx);
        w32_bind_label(ctx, loop);
        w32_b1(c, 0x8B); w32_b1(c, 0x04); w32_b1(c, 0x24);
        w32_b1(c, 0x8B); w32_b1(c, 0x00);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 0xE, done);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_call_iat(ctx, WIN_IAT_SLEEP);
        w32_jmp(ctx, loop);
        w32_bind_label(ctx, done);
        w32_add_esp(c, 4);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        w32_call_iat(ctx, WIN_IAT_GET_TICK_COUNT);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_SLEEP);
        return true;
    }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        uint32_t pfx = w32_add_cstr(ctx, "panic: ", 7);
        w32_b1(c, 0x6A); w32_b1(c, 7);
        w32_mov_eax_rdata(ctx, pfx);
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)-12);
        w32_call_label(ctx, ctx->rt_write);
        w32_add_esp(c, 12);
        w32_emit_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, 0), -12);
        uint32_t nl_off = w32_add_cstr(ctx, "\n", 1);
        w32_b1(c, 0x6A); w32_b1(c, 1);
        w32_mov_eax_rdata(ctx, nl_off);
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, (uint8_t)-12);
        w32_call_label(ctx, ctx->rt_write);
        w32_add_esp(c, 12);
        w32_b1(c, 0x6A); w32_b1(c, 2);
        w32_call_iat(ctx, WIN_IAT_EXIT_PROCESS);
        return true;
    }
    if (strcmp(name, "length") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_label(ctx, ctx->rt_strlen);
        w32_add_esp(c, 4);
        return true;
    }
    if (strcmp(name, "sqrt") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        w32_b1(c, 0xF2); w32_b1(c, 0x0F); w32_b1(c, 0x51); w32_b1(c, 0xC0);
        return true;
    }
    return false;
}
