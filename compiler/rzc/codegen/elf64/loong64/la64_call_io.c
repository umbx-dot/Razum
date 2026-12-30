#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

static void la64_print_arg(LA64Ctx *ctx, const Expression *arg) {
    TextBuffer *c = &ctx->code;
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        if (owned_string(arg->shape)) {
            la64_emit_addr(ctx, arg);
            la64_b4(c, 0x28C00084u);
        } else {
            la64_emit_expr(ctx, arg);
        }
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write_cstr);
    } else if (la64_is_slice(arg->shape) && arg->shape->element != NULL && arg->shape->element->kind == TYPE_CHAR) {
        la64_emit_slice_value(ctx, arg);
        la64_b4(c, 0x001500A6u);
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write);
    } else if (arg->type == TYPE_CHAR) {
        la64_emit_expr(ctx, arg);
        la64_push_a0(c);
        la64_li64(c, 4, 1);
        la64_b4(c, 0x00150065u);
        la64_li64(c, 6, 1);
        la64_bl(ctx, ctx->rt_write);
        la64_b4(c, 0x02C04063u);
    } else if (arg->type == TYPE_BOOL) {
        int l_f = la64_new_label(ctx);
        int l_e = la64_new_label(ctx);
        la64_emit_expr(ctx, arg);
        la64_bcond_zero(ctx, true, l_f);
        la64_li64(c, 4, 1);
        la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "true", 4));
        la64_li64(c, 6, 4);
        la64_b(ctx, l_e);
        la64_bind_label(ctx, l_f);
        la64_li64(c, 4, 1);
        la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "false", 5));
        la64_li64(c, 6, 5);
        la64_bind_label(ctx, l_e);
        la64_bl(ctx, ctx->rt_write);
    } else if (is_floating(arg->type)) {
        la64_emit_expr(ctx, arg);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write_f64);
    } else if (arg->type == TYPE_ULONG) {
        la64_emit_expr(ctx, arg);
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write_u64);
    } else {
        la64_emit_expr(ctx, arg);
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write_i64);
    }
}

bool la64_emit_call_io(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.is_free) {
        return true;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            la64_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        if (nl) {
            la64_li64(c, 4, 1);
            la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "\n", 1));
            la64_li64(c, 6, 1);
            la64_bl(ctx, ctx->rt_write);
        }
        return true;
    }
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        la64_li64(c, 4, 2);
        la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "panic: ", 7));
        la64_li64(c, 6, 7);
        la64_bl(ctx, ctx->rt_write);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 2);
        la64_bl(ctx, ctx->rt_write_cstr);
        la64_li64(c, 4, 2);
        la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "\n", 1));
        la64_li64(c, 6, 1);
        la64_bl(ctx, ctx->rt_write);
        la64_li64(c, 4, 2);
        la64_li64(c, 11, 94);
        la64_b4(c, 0x002B0000u);
        return true;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_li64(c, 11, 94);
        la64_b4(c, 0x002B0000u);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        la64_li64(c, 11, 172);
        la64_b4(c, 0x002B0000u);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_getenv);
        return true;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        la64_li64(c, 6, append ? 1 : 0);
        la64_bl(ctx, ctx->rt_write_file);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x5C000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "cannot write file", 17));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_li64(c, 4, 0);
        la64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_read_file);
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x58000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 12, la64_add_cstr(ctx, "cannot read file", 16));
        la64_b4(c, 0x29C000ACu);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "", 0));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_b4(c, 0x29C000A0u);
        la64_bind_label(ctx, end);
        return true;
    }
    return false;
}
