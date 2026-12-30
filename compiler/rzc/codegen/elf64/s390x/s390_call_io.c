#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_io(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_free) { return true; }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (s390_emit_call_stdio(ctx, expr)) { return true; }
    if (expr->call.target != NULL && !expr->call.target->is_library &&
        expr->call.target->name != NULL && strcmp(expr->call.target->name, "__rz_panic") != 0) {
        return false;
    }
    const char *nm = expr->call.name != NULL ? expr->call.name :
                     (expr->call.target != NULL ? expr->call.target->name : NULL);
    if (nm == NULL) { return false; }
    if (strcmp(nm, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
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
    if (strcmp(nm, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_li64(c, 1, 248);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (strcmp(nm, "os__Getpid") == 0) {
        s390_li64(c, 1, 20);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (strcmp(nm, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_getenv);
        return true;
    }
    if (strcmp(nm, "environment_entries") == 0) {
        s390_larl_data(ctx, 2, ctx->envp_off);
        s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0);
        return true;
    }
    if (strcmp(nm, "os_ensure_sig_page") == 0) {
        s390_li64(c, 2, 0);
        return true;
    }
    if ((strcmp(nm, "archive_image") == 0 || strcmp(nm, "http_https_image") == 0) && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_li64(c, 3, 0);
        s390_rxy(c, 0xE3, 0x24, 3, 0, 2, 0);
        s390_li64(c, 2, 0);
        return true;
    }
    if (strcmp(nm, "http_signal_action") == 0 && expr->call.arguments.count == 2) {
        s390_emit_addr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_pop_r3(c);
        s390_rxy(c, 0xE3, 0x24, 2, 0, 3, 0);
        s390_li64(c, 4, 0x10000000ULL);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 8);
        return true;
    }
    return false;
}
