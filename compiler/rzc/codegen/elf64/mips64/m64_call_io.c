#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

static void m64_print_arg(M64Ctx *ctx, const Expression *arg) {
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        if (owned_string(arg->shape)) {
            m64_emit_addr(ctx, arg);
            m64_ld(ctx, M_V0, M_V0, 0);
        } else {
            m64_emit_expr(ctx, arg);
        }
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write_cstr);
    } else if (m64_is_slice(arg->shape) && arg->shape->element != NULL && arg->shape->element->kind == TYPE_CHAR) {
        m64_emit_slice_value(ctx, arg);
        m64_mov(ctx, M_A2, M_V1);
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write);
    } else if (arg->type == TYPE_CHAR) {
        m64_emit_expr(ctx, arg);
        m64_push(ctx, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_mov(ctx, M_A1, M_SP);
        m64_li64(ctx, M_A2, 1);
        m64_jal(ctx, ctx->rt_write);
        m64_daddiu(ctx, M_SP, M_SP, 16);
    } else if (arg->type == TYPE_BOOL) {
        int l_f = m64_new_label(ctx), l_e = m64_new_label(ctx);
        m64_emit_expr(ctx, arg);
        m64_bcond_zero(ctx, true, l_f);
        m64_li64(ctx, M_A0, 1);
        m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "true", 4));
        m64_li64(ctx, M_A2, 4);
        m64_b(ctx, l_e);
        m64_bind_label(ctx, l_f);
        m64_li64(ctx, M_A0, 1);
        m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "false", 5));
        m64_li64(ctx, M_A2, 5);
        m64_bind_label(ctx, l_e);
        m64_jal(ctx, ctx->rt_write);
    } else if (is_floating(arg->type)) {
        m64_emit_expr(ctx, arg);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write_f64);
    } else if (arg->type == TYPE_ULONG) {
        m64_emit_expr(ctx, arg);
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write_u64);
    } else {
        m64_emit_expr(ctx, arg);
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write_i64);
    }
}

bool m64_emit_call_io(M64Ctx *ctx, const Expression *expr) {
    if (expr->call.is_free) { return true; }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            m64_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        if (nl) {
            m64_li64(ctx, M_A0, 1);
            m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "\n", 1));
            m64_li64(ctx, M_A2, 1);
            m64_jal(ctx, ctx->rt_write);
        }
        return true;
    }
    const char *name = expr->call.name;
    if (name == NULL) { return false; }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        m64_li64(ctx, M_A0, 2);
        m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "panic: ", 7));
        m64_li64(ctx, M_A2, 7);
        m64_jal(ctx, ctx->rt_write);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 2);
        m64_jal(ctx, ctx->rt_write_cstr);
        m64_li64(ctx, M_A0, 2);
        m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "\n", 1));
        m64_li64(ctx, M_A2, 1);
        m64_jal(ctx, ctx->rt_write);
        m64_li64(ctx, M_A0, 2);
        m64_li64(ctx, M_V0, M64_SYS_EXIT_GROUP);
        m64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_li64(ctx, M_V0, M64_SYS_EXIT_GROUP);
        m64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        m64_li64(ctx, M_V0, M64_SYS_GETPID);
        m64_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_getenv);
        return true;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_A0);
        m64_li64(ctx, M_A2, append ? 1 : 0);
        m64_jal(ctx, ctx->rt_write_file);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bcond_zero(ctx, true, ok);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "cannot write file", 17));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_li64(ctx, M_V0, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_jal(ctx, ctx->rt_read_file);
        m64_push(ctx, M_V0);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        m64_mov(ctx, M_A1, M_V0);
        m64_pop(ctx, M_V0);
        int ok = m64_new_label(ctx), end = m64_new_label(ctx);
        m64_bcond_zero(ctx, false, ok);
        m64_adr_rodata(ctx, M_T0, m64_add_cstr(ctx, "cannot read file", 16));
        m64_sd(ctx, M_T0, M_A1, 0);
        m64_adr_rodata(ctx, M_V0, m64_add_cstr(ctx, "", 0));
        m64_b(ctx, end);
        m64_bind_label(ctx, ok);
        m64_sd(ctx, M_ZERO, M_A1, 0);
        m64_bind_label(ctx, end);
        return true;
    }
    return false;
}
