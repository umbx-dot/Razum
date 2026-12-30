#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

static bool emit_stdio_print(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *nm = expr->call.target != NULL ? expr->call.target->name : expr->call.name;
    bool nl = nm != NULL && strncmp(nm, "print_", 6) == 0;
    for (int i = 0; i < expr->call.arguments.count; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        if (arg->type == TYPE_STRING) {
            s390_emit_expr(ctx, arg);
            s390_rre(c, 0xB904u, 3, 2);
            s390_li64(c, 2, 1);
            s390_brasl(ctx, ctx->rt_write_cstr);
        } else if (s390_is_slice(arg->shape)) {
            s390_emit_slice_expr(ctx, arg);
            s390_rre(c, 0xB904u, 4, 3);
            s390_rre(c, 0xB904u, 3, 2);
            s390_li64(c, 2, 1);
            s390_brasl(ctx, ctx->rt_write);
        } else if (arg->type == TYPE_CHAR) {
            s390_emit_expr(ctx, arg);
            s390_agfi(c, 15, -8);
            s390_rxy(c, 0xE3, 0x72, 2, 0, 15, 0);
            s390_li64(c, 2, 1);
            s390_rre(c, 0xB904u, 3, 15);
            s390_li64(c, 4, 1);
            s390_brasl(ctx, ctx->rt_write);
            s390_agfi(c, 15, 8);
        } else if (is_floating(arg->type)) {
            s390_emit_expr(ctx, arg);
            s390_li64(c, 2, 1);
            s390_brasl(ctx, ctx->rt_write_double);
        } else if (arg->type == TYPE_ULONG) {
            s390_emit_expr(ctx, arg);
            s390_rre(c, 0xB904u, 3, 2);
            s390_li64(c, 2, 1);
            s390_brasl(ctx, ctx->rt_write_u64);
        } else {
            s390_emit_expr(ctx, arg);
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

bool s390_emit_call_stdio(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_print) { return emit_stdio_print(ctx, expr); }
    const char *nm = expr->call.name != NULL ? expr->call.name :
                     (expr->call.target != NULL ? expr->call.target->name : NULL);
    if (nm == NULL) { return false; }
    if (expr->call.target != NULL && !expr->call.target->is_library) { return false; }
    if (strcmp(nm, "flush_output") == 0) { return true; }
    if (strcmp(nm, "print_char") == 0 || strcmp(nm, "print_chars") == 0 ||
        strcmp(nm, "print_double") == 0 || strcmp(nm, "print_float") == 0 ||
        strcmp(nm, "print_long") == 0 || strcmp(nm, "print_string") == 0 ||
        strcmp(nm, "print_ulong") == 0 || strcmp(nm, "write_char") == 0 ||
        strcmp(nm, "write_chars") == 0 || strcmp(nm, "write_double") == 0 ||
        strcmp(nm, "write_float") == 0 || strcmp(nm, "write_long") == 0 ||
        strcmp(nm, "write_string") == 0 || strcmp(nm, "write_ulong") == 0) {
        return emit_stdio_print(ctx, expr);
    }
    if (strcmp(nm, "print_line") == 0 && expr->call.arguments.count == 0) {
        s390_li64(c, 2, 1);
        s390_larl_rodata(ctx, 3, s390_add_cstr(ctx, "\n", 1));
        s390_li64(c, 4, 1);
        s390_brasl(ctx, ctx->rt_write);
        return true;
    }
    if ((strcmp(nm, "write_error") == 0 || strcmp(nm, "print_error") == 0) && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_li64(c, 2, 2);
        s390_brasl(ctx, ctx->rt_write_cstr);
        return true;
    }
    if (strcmp(nm, "write_formatted_text") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_li64(c, 2, 1);
        s390_brasl(ctx, ctx->rt_write_cstr);
        return true;
    }
    if (strcmp(nm, "read_input") == 0 && expr->call.arguments.count == 1) {
        s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_read_line);
        s390_rre(c, 0xB902u, 2, 2);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_brcl(ctx, 10, ok);
        s390_li64(c, 2, 0);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 1);
        s390_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(nm, "read_int") == 0 || strcmp(nm, "read_long") == 0) && expr->call.arguments.count == 0) {
        s390_brasl(ctx, ctx->rt_read_int);
        return true;
    }
    if (strcmp(nm, "read_double") == 0 && expr->call.arguments.count == 0) {
        s390_brasl(ctx, ctx->rt_read_double);
        return true;
    }
    if (strcmp(nm, "read_input_byte") == 0 && expr->call.arguments.count == 1) {
        s390_emit_addr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0);
        s390_agfi(c, 15, -8);
        s390_rre(c, 0xB904u, 3, 15);
        s390_li64(c, 4, 1);
        s390_li64(c, 1, 3);
        s390_be2(c, 0x0A00u);
        int one = s390_new_label(ctx);
        int eof = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_li64(c, 3, 1);
        s390_rre(c, 0xB920u, 2, 3);
        s390_brcl(ctx, 8, one);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 8, eof);
        s390_li64(c, 2, (uint64_t)-2);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, eof);
        s390_li64(c, 2, (uint64_t)-1);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, one);
        s390_rxy(c, 0xE3, 0x90, 2, 0, 15, 0);
        s390_bind_label(ctx, end);
        s390_agfi(c, 15, 8);
        return true;
    }
    return false;
}
