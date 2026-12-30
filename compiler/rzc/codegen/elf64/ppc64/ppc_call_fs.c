#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

bool ppc_emit_call_fs(PPCCtx *ctx, const Expression *expr) {
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Exists") == 0 || strcmp(expr->call.name, "os__IsDir") == 0 ||
         strcmp(expr->call.name, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_stat_kind);
        int yes = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        if (strcmp(expr->call.name, "os__IsDir") == 0) {
            ppc_cmpdi(ctx, PPC_A0, 2);
            ppc_bcond(ctx, 2, true, yes);
        } else if (strcmp(expr->call.name, "os__IsFile") == 0) {
            ppc_cmpdi(ctx, PPC_A0, 1);
            ppc_bcond(ctx, 2, true, yes);
        } else {
            ppc_bcond_zero(ctx, false, yes);
        }
        ppc_li64(ctx, PPC_A0, 0);
        ppc_b(ctx, end);
        ppc_bind_label(ctx, yes);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_file_size);
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        int bad = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, true, bad);
        ppc_li64(ctx, PPC_T1, 0);
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_b(ctx, end);
        ppc_bind_label(ctx, bad);
        ppc_adr_rodata(ctx, PPC_T1, ppc_add_cstr(ctx, "cannot stat file", 16));
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_li64(ctx, PPC_A0, (uint64_t)-1);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Rename") == 0 && expr->call.arguments.count == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A3, PPC_A0);
        ppc_pop_a1(ctx);
        ppc_li64(ctx, PPC_A0, (uint64_t)-100);
        ppc_li64(ctx, PPC_A2, (uint64_t)-100);
        ppc_li64(ctx, PPC_A4, 0);
        ppc_li64(ctx, PPC_R0, 357);
        ppc_syscall(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, false, ok);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "cannot rename path", 18));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Remove") == 0 || strcmp(expr->call.name, "os__RemoveDir") == 0) &&
        expr->call.arguments.count == 1) {
        bool is_dir = strcmp(expr->call.name, "os__RemoveDir") == 0;
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, (uint64_t)-100);
        ppc_li64(ctx, PPC_A2, is_dir ? 0x200 : 0);
        ppc_li64(ctx, PPC_R0, 292);
        ppc_syscall(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, false, ok);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, is_dir ? "cannot remove directory" : "cannot remove file", is_dir ? 23 : 18));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Mkdir") == 0 || strcmp(expr->call.name, "os__MkdirAll") == 0) &&
        expr->call.arguments.count == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, (uint64_t)-100);
        ppc_li64(ctx, PPC_A2, 0755);
        ppc_li64(ctx, PPC_R0, 287);
        ppc_syscall(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, false, ok);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "cannot create directory", 23));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Getwd") == 0 && expr->call.arguments.count == 1) {
        ppc_bl(ctx, ctx->rt_getwd);
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_bcond_zero(ctx, false, ok);
        ppc_adr_rodata(ctx, PPC_T1, ppc_add_cstr(ctx, "cannot get working directory", 28));
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "", 0));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_T1, 0);
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Chdir") == 0 && expr->call.arguments.count == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_li64(ctx, PPC_R0, 12);
        ppc_syscall(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, false, ok);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "cannot change directory", 23));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    return false;
}
