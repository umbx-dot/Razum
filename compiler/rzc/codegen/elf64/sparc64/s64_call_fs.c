#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

bool s64_emit_call_fs(S64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    int argc = expr->call.arguments.count;
    if ((strcmp(name, "os__Exists") == 0 || strcmp(name, "os__IsDir") == 0 ||
         strcmp(name, "os__IsFile") == 0) && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_stat_kind);
        int yes = s64_new_label(ctx), end = s64_new_label(ctx);
        if (strcmp(name, "os__IsDir") == 0) {
            s64_li64(ctx, S_G2, 2);
            s64_bcmp(ctx, 0x01u, S_O0, S_G2, yes);
        } else if (strcmp(name, "os__IsFile") == 0) {
            s64_li64(ctx, S_G2, 1);
            s64_bcmp(ctx, 0x01u, S_O0, S_G2, yes);
        } else {
            s64_bcond_zero(ctx, false, yes);
        }
        s64_li64(ctx, S_O0, 0);
        s64_b(ctx, end);
        s64_bind_label(ctx, yes);
        s64_li64(ctx, S_O0, 1);
        s64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__FileSize") == 0 && argc == 2) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_file_size);
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        int bad = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcmp(ctx, 0x03u, S_O0, S_G0, bad);
        s64_stx(ctx, S_G0, S_O1, 0);
        s64_b(ctx, end);
        s64_bind_label(ctx, bad);
        s64_adr_rodata(ctx, S_G2, s64_add_cstr(ctx, "cannot stat file", 16));
        s64_stx(ctx, S_G2, S_O1, 0);
        s64_li64(ctx, S_O0, (uint64_t)-1);
        s64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Rename") == 0 && argc == 2) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_mov(ctx, S_O3, S_O0);
        s64_pop(ctx, S_O1);
        s64_li64(ctx, S_O0, (uint64_t)-100);
        s64_li64(ctx, S_O2, (uint64_t)-100);
        s64_li64(ctx, S_O4, 0);
        s64_li64(ctx, S_G1, S64_SYS_RENAMEAT2);
        s64_syscall(ctx);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_O0, S_G0, ok);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "cannot rename path", 18));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Remove") == 0 || strcmp(name, "os__RemoveDir") == 0) && argc == 1) {
        bool is_dir = strcmp(name, "os__RemoveDir") == 0;
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, (uint64_t)-100);
        s64_li64(ctx, S_O2, is_dir ? 0x200 : 0);
        s64_li64(ctx, S_G1, S64_SYS_UNLINKAT);
        s64_syscall(ctx);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_O0, S_G0, ok);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, is_dir ? "cannot remove directory" : "cannot remove file", is_dir ? 23 : 18));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Mkdir") == 0 || strcmp(name, "os__MkdirAll") == 0) && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, (uint64_t)-100);
        s64_li64(ctx, S_O2, 0755);
        s64_li64(ctx, S_G1, S64_SYS_MKDIRAT);
        s64_syscall(ctx);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_O0, S_G0, ok);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "cannot create directory", 23));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Getwd") == 0 && argc == 1) {
        s64_call(ctx, ctx->rt_getwd);
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcond_zero(ctx, false, ok);
        s64_adr_rodata(ctx, S_G2, s64_add_cstr(ctx, "cannot get working directory", 28));
        s64_stx(ctx, S_G2, S_O1, 0);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "", 0));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_stx(ctx, S_G0, S_O1, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Chdir") == 0 && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_li64(ctx, S_G1, S64_SYS_CHDIR);
        s64_syscall(ctx);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcmp(ctx, 0x0Bu, S_O0, S_G0, ok);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "cannot change directory", 23));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    return false;
}
