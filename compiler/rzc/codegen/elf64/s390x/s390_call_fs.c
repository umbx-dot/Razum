#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_fs(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Exists") == 0 || strcmp(expr->call.name, "os__IsDir") == 0 ||
         strcmp(expr->call.name, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_stat_kind);
        int yes = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        if (strcmp(expr->call.name, "os__IsDir") == 0) {
            s390_li64(c, 3, 2);
            s390_rre(c, 0xB920u, 2, 3);
            s390_brcl(ctx, 8, yes);
        } else if (strcmp(expr->call.name, "os__IsFile") == 0) {
            s390_li64(c, 3, 1);
            s390_rre(c, 0xB920u, 2, 3);
            s390_brcl(ctx, 8, yes);
        } else {
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 7, yes);
        }
        s390_li64(c, 2, 0);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, yes);
        s390_li64(c, 2, 1);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_file_size);
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        int bad = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 4, bad);
        s390_li64(c, 4, 0);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, bad);
        s390_larl_rodata(ctx, 4, s390_add_cstr(ctx, "cannot stat file", 16));
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_li64(c, 2, (uint64_t)-1);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Rename") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 5, 2);
        s390_pop_r3(c);
        s390_li64(c, 2, (uint64_t)-100);
        s390_li64(c, 4, (uint64_t)-100);
        s390_li64(c, 1, 295);
        s390_be2(c, 0x0A00u);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 10, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "cannot rename path", 18));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Remove") == 0 || strcmp(expr->call.name, "os__RemoveDir") == 0) &&
        expr->call.arguments.count == 1) {
        bool is_dir = strcmp(expr->call.name, "os__RemoveDir") == 0;
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_li64(c, 2, (uint64_t)-100);
        s390_li64(c, 4, is_dir ? 0x200 : 0);
        s390_li64(c, 1, 294);
        s390_be2(c, 0x0A00u);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 10, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, is_dir ? "cannot remove directory" : "cannot remove file", is_dir ? 23 : 18));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Mkdir") == 0 || strcmp(expr->call.name, "os__MkdirAll") == 0) &&
        expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_li64(c, 2, (uint64_t)-100);
        s390_li64(c, 4, 0755);
        s390_li64(c, 1, 289);
        s390_be2(c, 0x0A00u);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 10, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "cannot create directory", 23));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Getwd") == 0 && expr->call.arguments.count == 1) {
        s390_brasl(ctx, ctx->rt_getwd);
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 7, ok);
        s390_larl_rodata(ctx, 4, s390_add_cstr(ctx, "cannot get working directory", 28));
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "", 0));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 4, 0);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Chdir") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_li64(c, 1, 12);
        s390_be2(c, 0x0A00u);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 10, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "cannot change directory", 23));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    return false;
}
