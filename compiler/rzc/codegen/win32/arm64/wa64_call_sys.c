#include "codegen/win32/arm64/wa64_internal.h"

bool wa64_emit_call_sys(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-12);
        wa64_adr_rdata(ctx, 1, wa64_add_cstr(ctx, "panic: ", 7));
        wa64_mov_imm(c, 2, 7);
        wa64_bl(ctx, ctx->rt_write);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_b4(c, 0xAA0003E1u);
        wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-12);
        wa64_bl(ctx, ctx->rt_write_cstr);
        wa64_mov_imm(c, 0, (uint64_t)(uint32_t)-12);
        wa64_adr_rdata(ctx, 1, wa64_add_cstr(ctx, "\n", 1));
        wa64_mov_imm(c, 2, 1);
        wa64_bl(ctx, ctx->rt_write);
        wa64_mov_imm(c, 0, 2);
        wa64_call_iat(ctx, WIN_IAT_EXIT_PROCESS);
        return true;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_EXIT_PROCESS);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        wa64_call_iat(ctx, WIN_IAT_GET_CURRENT_PID);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_bl(ctx, ctx->rt_getenv);
        return true;
    }
    if (strcmp(name, "os__Getwd") == 0 && expr->call.arguments.count == 1) {
        wa64_bl(ctx, ctx->rt_getwd);
        wa64_push_x0(c);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_b4(c, 0xAA0003E1u);
        wa64_pop_x0(c);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 9, wa64_add_cstr(ctx, "cannot get working directory", 28));
        wa64_b4(c, 0xF9000029u);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "", 0));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_b4(c, 0xF900003Fu);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Chdir") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_SET_CUR_DIR);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot change directory", 23));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "__rz_go_spawn") == 0 || strcmp(name, "__rz_coro_spawn") == 0) && expr->call.arguments.count == 2) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_push_x0(c);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_b4(c, 0xAA0003E3u);
        wa64_pop_x0(c);
        wa64_b4(c, 0xAA0003E2u);
        wa64_mov_imm(c, 0, 0);
        wa64_mov_imm(c, 1, 0);
        wa64_mov_imm(c, 4, 0);
        wa64_mov_imm(c, 5, 0);
        wa64_call_iat(ctx, WIN_IAT_CREATE_THREAD);
        int gs_done = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 0, gs_done);
        wa64_call_iat(ctx, WIN_IAT_CLOSE_HANDLE);
        wa64_bind_label(ctx, gs_done);
        return true;
    }
    if ((strcmp(name, "wait_group_add") == 0 && expr->call.arguments.count == 2) ||
        (strcmp(name, "wait_group_done") == 0 && expr->call.arguments.count == 1)) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { wa64_emit_addr(ctx, wg); } else { wa64_emit_expr(ctx, wg); }
        wa64_push_x0(c);
        if (expr->call.arguments.count == 2) {
            wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        } else {
            wa64_b4(c, 0x92800000u);
        }
        wa64_b4(c, 0xAA0003EBu);
        wa64_pop_x0(c);
        wa64_b4(c, 0xC85FFC09u);
        wa64_b4(c, 0x8B0B0129u);
        wa64_b4(c, 0xC80CFC09u);
        wa64_b4(c, 0x35FFFFACu);
        return true;
    }
    if (strcmp(name, "wait_group_wait") == 0 && expr->call.arguments.count == 1) {
        const Expression *wg = LIST_AT(expr->call.arguments, Expression, 0);
        if (wg->type == TYPE_STRUCT) { wa64_emit_addr(ctx, wg); } else { wa64_emit_expr(ctx, wg); }
        wa64_push_x0(c);
        int loop = wa64_new_label(ctx);
        int done = wa64_new_label(ctx);
        wa64_bind_label(ctx, loop);
        wa64_b4(c, 0xF94003E9u);
        wa64_b4(c, 0xC8DFFD29u);
        wa64_b4(c, 0xF100013Fu);
        wa64_bcond(ctx, 13, done);
        wa64_mov_imm(c, 0, 0);
        wa64_call_iat(ctx, WIN_IAT_SLEEP);
        wa64_b(ctx, loop);
        wa64_bind_label(ctx, done);
        wa64_pop_x0(c);
        return true;
    }
    if (strcmp(name, "time__NowUnixMs") == 0 ||
        strcmp(name, "time__NowMonotonicNs") == 0 ||
        strcmp(name, "time_monotonic_ns") == 0) {
        wa64_call_iat(ctx, WIN_IAT_GET_TICK_COUNT);
        return true;
    }
    if (strcmp(name, "time__Sleep") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_SLEEP);
        return true;
    }
    if (strcmp(name, "length") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_bl(ctx, ctx->rt_strlen);
        return true;
    }
    if (strcmp(name, "sqrt") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_emit_cast(ctx, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_DOUBLE);
        wa64_b4(c, 0x1E61C000u);
        return true;
    }
    return false;
}
