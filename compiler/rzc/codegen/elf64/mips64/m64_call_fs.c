#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

bool m64_emit_call_fs(M64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    int argc = expr->call.arguments.count;
    if ((strcmp(name, "os__Exists") == 0 || strcmp(name, "os__IsDir") == 0 ||
         strcmp(name, "os__IsFile") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_stat_kind);
        int yes = m64_new_label(ctx), end = m64_new_label(ctx);
        if (strcmp(name, "os__IsDir") == 0) {
            m64_li64(ctx, M_T0, 2);
            m64_bcmp(ctx, 0x04u, M_V0, M_T0, yes);
        } else if (strcmp(name, "os__IsFile") == 0) {
            m64_li64(ctx, M_T0, 1);
            m64_bcmp(ctx, 0x04u, M_V0, M_T0, yes);
        } else {
            m64_bcond_zero(ctx, false, yes);
        }
        m64_li64(ctx, M_V0, 0);
        m64_b(ctx, end);
        m64_bind_label(ctx, yes);
        m64_li64(ctx, M_V0, 1);
        m64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__FileSize") == 0 && argc == 2) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_file_size);
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_V0);
        int bad = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bgez(ctx, M_V0, false, bad);
        m64_sd(ctx, M_ZERO, M_A1, 0);
        m64_b(ctx, end);
        m64_bind_label(ctx, bad);
        m64_adr_rodata(ctx, M_T0, m64_add_cstr(ctx, "cannot stat file", 16));
        m64_sd(ctx, M_T0, M_A1, 0);
        m64_li64(ctx, M_V0, (uint64_t)-1);
        m64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Rename") == 0 && argc == 2) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_mov(ctx, M_A3, M_V0);
        m64_pop(ctx, M_A1);
        m64_li64(ctx, M_A0, (uint64_t)-100);
        m64_li64(ctx, M_A2, (uint64_t)-100);
        m64_li64(ctx, M_A4, 0);
        m64_li64(ctx, M_V0, M64_SYS_RENAMEAT2);
        m64_syscall(ctx);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bgez(ctx, M_V0, true, ok);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "cannot rename path", 18));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Remove") == 0 || strcmp(name, "os__RemoveDir") == 0) && argc == 1) {
        bool is_dir = strcmp(name, "os__RemoveDir") == 0;
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, (uint64_t)-100);
        m64_li64(ctx, M_A2, is_dir ? 0x200 : 0);
        m64_li64(ctx, M_V0, M64_SYS_UNLINKAT);
        m64_syscall(ctx);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bgez(ctx, M_V0, true, ok);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, is_dir ? "cannot remove directory" : "cannot remove file", is_dir ? 23 : 18));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Mkdir") == 0 || strcmp(name, "os__MkdirAll") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, (uint64_t)-100);
        m64_li64(ctx, M_A2, 0755);
        m64_li64(ctx, M_V0, M64_SYS_MKDIRAT);
        m64_syscall(ctx);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bgez(ctx, M_V0, true, ok);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "cannot create directory", 23));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Getwd") == 0 && argc == 1) {
        m64_jal(ctx, ctx->rt_getwd);
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_V0);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bcond_zero(ctx, false, ok);
        m64_adr_rodata(ctx, M_T0, m64_add_cstr(ctx, "cannot get working directory", 28));
        m64_sd(ctx, M_T0, M_A1, 0);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "", 0));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_sd(ctx, M_ZERO, M_A1, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Chdir") == 0 && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_li64(ctx, M_V0, M64_SYS_CHDIR);
        m64_syscall(ctx);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bgez(ctx, M_V0, true, ok);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "cannot change directory", 23));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    return false;
}
