#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

static void s64_print_arg(S64Ctx *ctx, const Expression *arg) {
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        if (owned_string(arg->shape)) {
            s64_emit_addr(ctx, arg);
            s64_ldx(ctx, S_O0, S_O0, 0);
        } else {
            s64_emit_expr(ctx, arg);
        }
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write_cstr);
    } else if (s64_is_slice(arg->shape) && arg->shape->element != NULL && arg->shape->element->kind == TYPE_CHAR) {
        s64_emit_slice_value(ctx, arg);
        s64_mov(ctx, S_O2, S_O1);
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write);
    } else if (arg->type == TYPE_CHAR) {
        s64_emit_expr(ctx, arg);
        s64_push(ctx, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_sp_addr(ctx, S_O1, 7);
        s64_li64(ctx, S_O2, 1);
        s64_call(ctx, ctx->rt_write);
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
    } else if (arg->type == TYPE_BOOL) {
        int l_f = s64_new_label(ctx), l_e = s64_new_label(ctx);
        s64_emit_expr(ctx, arg);
        s64_bcond_zero(ctx, true, l_f);
        s64_li64(ctx, S_O0, 1);
        s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "true", 4));
        s64_li64(ctx, S_O2, 4);
        s64_b(ctx, l_e);
        s64_bind_label(ctx, l_f);
        s64_li64(ctx, S_O0, 1);
        s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "false", 5));
        s64_li64(ctx, S_O2, 5);
        s64_bind_label(ctx, l_e);
        s64_call(ctx, ctx->rt_write);
    } else if (is_floating(arg->type)) {
        s64_emit_expr(ctx, arg);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write_f64);
    } else if (arg->type == TYPE_ULONG) {
        s64_emit_expr(ctx, arg);
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write_u64);
    } else {
        s64_emit_expr(ctx, arg);
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write_i64);
    }
}

bool s64_emit_call_io(S64Ctx *ctx, const Expression *expr) {
    if (expr->call.is_free) { return true; }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            s64_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        if (nl) {
            s64_li64(ctx, S_O0, 1);
            s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "\n", 1));
            s64_li64(ctx, S_O2, 1);
            s64_call(ctx, ctx->rt_write);
        }
        return true;
    }
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        s64_li64(ctx, S_O0, 2);
        s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "panic: ", 7));
        s64_li64(ctx, S_O2, 7);
        s64_call(ctx, ctx->rt_write);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 2);
        s64_call(ctx, ctx->rt_write_cstr);
        s64_li64(ctx, S_O0, 2);
        s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "\n", 1));
        s64_li64(ctx, S_O2, 1);
        s64_call(ctx, ctx->rt_write);
        s64_li64(ctx, S_O0, 2);
        s64_li64(ctx, S_G1, S64_SYS_EXIT_GROUP);
        s64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_li64(ctx, S_G1, S64_SYS_EXIT_GROUP);
        s64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        s64_li64(ctx, S_G1, S64_SYS_GETPID);
        s64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_getenv);
        return true;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        s64_li64(ctx, S_O2, append ? 1 : 0);
        s64_call(ctx, ctx->rt_write_file);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcond_zero(ctx, true, ok);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "cannot write file", 17));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_li64(ctx, S_O0, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_read_file);
        s64_push(ctx, S_O0);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s64_mov(ctx, S_O1, S_O0);
        s64_pop(ctx, S_O0);
        int ok = s64_new_label(ctx), end = s64_new_label(ctx);
        s64_bcond_zero(ctx, false, ok);
        s64_adr_rodata(ctx, S_G2, s64_add_cstr(ctx, "cannot read file", 16));
        s64_stx(ctx, S_G2, S_O1, 0);
        s64_adr_rodata(ctx, S_O0, s64_add_cstr(ctx, "", 0));
        s64_b(ctx, end);
        s64_bind_label(ctx, ok);
        s64_stx(ctx, S_G0, S_O1, 0);
        s64_bind_label(ctx, end);
        return true;
    }
    return false;
}
