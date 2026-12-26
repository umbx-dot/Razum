#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_io(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_free) {
        return true;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
            if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
                if (owned_string(arg->shape)) {
                    s390_emit_addr(ctx, arg);
                    s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0);
                } else {
                    s390_emit_expr(ctx, arg);
                }
                s390_rre(c, 0xB904u, 3, 2);
                s390_li64(c, 2, 1);
                s390_brasl(ctx, ctx->rt_write_cstr);
            } else if (arg->type == TYPE_CHAR) {
                s390_emit_expr(ctx, arg);
                s390_agfi(c, 15, -8);
                s390_rxy(c, 0xE3, 0x72, 2, 0, 15, 0);
                s390_li64(c, 2, 1);
                s390_rre(c, 0xB904u, 3, 15);
                s390_li64(c, 4, 1);
                s390_brasl(ctx, ctx->rt_write);
                s390_agfi(c, 15, 8);
            } else {
                s390_emit_expr(ctx, arg);
                if (is_floating(arg->type)) {
                    s390_be2(c, 0xB3A9u); s390_b1(c, 0x50); s390_b1(c, 0x20);
                }
                s390_rre(c, 0xB904u, 3, 2);
                s390_li64(c, 2, 1);
                s390_brasl(ctx, ctx->rt_write_i64);
            }
        }
        if (nl) {
            s390_li64(c, 2, 1);
            s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, "\n", 1));
            s390_li64(c, 4, 1);
            s390_brasl(ctx, ctx->rt_write);
        }
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        s390_li64(c, 2, 2);
        s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, "panic: ", 7));
        s390_li64(c, 4, 7);
        s390_brasl(ctx, ctx->rt_write);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_li64(c, 2, 2);
        s390_brasl(ctx, ctx->rt_write_cstr);
        s390_li64(c, 2, 2);
        s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, "\n", 1));
        s390_li64(c, 4, 1);
        s390_brasl(ctx, ctx->rt_write);
        s390_li64(c, 2, 2);
        s390_li64(c, 1, 248);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_li64(c, 1, 248);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Getpid") == 0) {
        s390_li64(c, 1, 20);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_getenv);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__WriteFile") == 0 || strcmp(expr->call.name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(expr->call.name, "os__AppendFile") == 0;
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_li64(c, 4, append ? 1 : 0);
        s390_brasl(ctx, ctx->rt_write_file);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 8, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "cannot write file", 17));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_read_file);
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 7, ok);
        s390_larl_rodata(ctx, 4, s390_add_cstr(ctx, "cannot read file", 16));
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "", 0));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 4, 0);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    return false;
}
