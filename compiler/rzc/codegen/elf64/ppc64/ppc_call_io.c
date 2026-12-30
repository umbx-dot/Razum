#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

static void ppc_print_arg(PPCCtx *ctx, const Expression *arg) {
    if (arg->type == TYPE_STRING || owned_string(arg->shape)) {
        if (owned_string(arg->shape)) {
            ppc_emit_addr(ctx, arg);
            ppc_ld(ctx, PPC_A0, PPC_A0, 0);
        } else {
            ppc_emit_expr(ctx, arg);
        }
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write_cstr);
    } else if (ppc_is_slice(arg->shape) && arg->shape->element != NULL && arg->shape->element->kind == TYPE_CHAR) {
        ppc_emit_slice_value(ctx, arg);
        ppc_mr(ctx, PPC_A2, PPC_A1);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write);
    } else if (arg->type == TYPE_CHAR) {
        ppc_emit_expr(ctx, arg);
        ppc_push_a0(ctx);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_mr(ctx, PPC_A1, PPC_SP);
        ppc_li64(ctx, PPC_A2, 1);
        ppc_bl(ctx, ctx->rt_write);
        ppc_sp_free(ctx, 8);
    } else if (arg->type == TYPE_BOOL) {
        int l_f = ppc_new_label(ctx);
        int l_e = ppc_new_label(ctx);
        ppc_emit_expr(ctx, arg);
        ppc_bcond_zero(ctx, true, l_f);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "true", 4));
        ppc_li64(ctx, PPC_A2, 4);
        ppc_b(ctx, l_e);
        ppc_bind_label(ctx, l_f);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "false", 5));
        ppc_li64(ctx, PPC_A2, 5);
        ppc_bind_label(ctx, l_e);
        ppc_bl(ctx, ctx->rt_write);
    } else if (is_floating(arg->type)) {
        ppc_emit_expr(ctx, arg);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write_f64);
    } else if (arg->type == TYPE_ULONG) {
        ppc_emit_expr(ctx, arg);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write_u64);
    } else {
        ppc_emit_expr(ctx, arg);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write_i64);
    }
}

bool ppc_emit_call_io(PPCCtx *ctx, const Expression *expr) {
    if (expr->call.is_free) {
        return true;
    }
    if (expr->call.is_print_sequence) {
        for (int i = 0; i < expr->call.arguments.count; i++) {
            ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        return true;
    }
    if (expr->call.is_print) {
        bool nl = expr->call.target != NULL && strncmp(expr->call.target->name, "print_", 6) == 0;
        for (int i = 0; i < expr->call.arguments.count; i++) {
            ppc_print_arg(ctx, LIST_AT(expr->call.arguments, Expression, i));
        }
        if (nl) {
            ppc_li64(ctx, PPC_A0, 1);
            ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "\n", 1));
            ppc_li64(ctx, PPC_A2, 1);
            ppc_bl(ctx, ctx->rt_write);
        }
        return true;
    }
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if (strcmp(name, "__rz_panic") == 0 && expr->call.arguments.count == 1) {
        ppc_li64(ctx, PPC_A0, 2);
        ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "panic: ", 7));
        ppc_li64(ctx, PPC_A2, 7);
        ppc_bl(ctx, ctx->rt_write);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 2);
        ppc_bl(ctx, ctx->rt_write_cstr);
        ppc_li64(ctx, PPC_A0, 2);
        ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "\n", 1));
        ppc_li64(ctx, PPC_A2, 1);
        ppc_bl(ctx, ctx->rt_write);
        ppc_li64(ctx, PPC_A0, 2);
        ppc_li64(ctx, PPC_R0, 234);
        ppc_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Exit") == 0 && expr->call.arguments.count == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_li64(ctx, PPC_R0, 234);
        ppc_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getpid") == 0) {
        ppc_li64(ctx, PPC_R0, 20);
        ppc_syscall(ctx);
        return true;
    }
    if (strcmp(name, "os__Getenv") == 0 && expr->call.arguments.count == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_getenv);
        return true;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        ppc_li64(ctx, PPC_A2, append ? 1 : 0);
        ppc_bl(ctx, ctx->rt_write_file);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_bcond_zero(ctx, true, ok);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "cannot write file", 17));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_A0, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_read_file);
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        int ok = ppc_new_label(ctx);
        int end = ppc_new_label(ctx);
        ppc_bcond_zero(ctx, false, ok);
        ppc_adr_rodata(ctx, PPC_T1, ppc_add_cstr(ctx, "cannot read file", 16));
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_adr_rodata(ctx, PPC_A0, ppc_add_cstr(ctx, "", 0));
        ppc_b(ctx, end);
        ppc_bind_label(ctx, ok);
        ppc_li64(ctx, PPC_T1, 0);
        ppc_std(ctx, PPC_T1, PPC_A1, 0);
        ppc_bind_label(ctx, end);
        return true;
    }
    return false;
}
