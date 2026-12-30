#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

static void ppc_emit_nl_if(PPCCtx *ctx, bool nl) {
    if (!nl) { return; }
    ppc_li64(ctx, PPC_A0, 1);
    ppc_adr_rodata(ctx, PPC_A1, ppc_add_cstr(ctx, "\n", 1));
    ppc_li64(ctx, PPC_A2, 1);
    ppc_bl(ctx, ctx->rt_write);
}

bool ppc_emit_call_stdio(PPCCtx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "flush_output") == 0) { return true; }
    if (strcmp(name, "print_line") == 0 && argc == 0) {
        ppc_emit_nl_if(ctx, true);
        return true;
    }
    if ((strcmp(name, "print_string") == 0 || strcmp(name, "write_string") == 0 ||
         strcmp(name, "write_formatted_text") == 0 || strcmp(name, "write_error") == 0) && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, strcmp(name, "write_error") == 0 ? 2 : 1);
        ppc_bl(ctx, ctx->rt_write_cstr);
        ppc_emit_nl_if(ctx, strcmp(name, "print_string") == 0);
        return true;
    }
    if ((strcmp(name, "print_char") == 0 || strcmp(name, "write_char") == 0) && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_mr(ctx, PPC_A1, PPC_SP);
        ppc_li64(ctx, PPC_A2, 1);
        ppc_bl(ctx, ctx->rt_write);
        ppc_sp_free(ctx, 8);
        ppc_emit_nl_if(ctx, strcmp(name, "print_char") == 0);
        return true;
    }
    if ((strcmp(name, "print_chars") == 0 || strcmp(name, "write_chars") == 0) && argc == 1) {
        ppc_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A2, PPC_A1);
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write);
        ppc_emit_nl_if(ctx, strcmp(name, "print_chars") == 0);
        return true;
    }
    if ((strcmp(name, "print_long") == 0 || strcmp(name, "write_long") == 0 ||
         strcmp(name, "print_ulong") == 0 || strcmp(name, "write_ulong") == 0) && argc == 1) {
        bool uns = strstr(name, "ulong") != NULL;
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, uns ? ctx->rt_write_u64 : ctx->rt_write_i64);
        ppc_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if ((strcmp(name, "print_double") == 0 || strcmp(name, "write_double") == 0 ||
         strcmp(name, "print_float") == 0 || strcmp(name, "write_float") == 0) && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_li64(ctx, PPC_A0, 1);
        ppc_bl(ctx, ctx->rt_write_f64);
        ppc_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if (strcmp(name, "read_input_byte") == 0 && argc == 1) {
        int retry = ppc_new_label(ctx), eof = ppc_new_label(ctx);
        int err = ppc_new_label(ctx), done = ppc_new_label(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_sp_alloc(ctx, 16);
        ppc_std(ctx, 24, PPC_SP, 8);
        ppc_ld(ctx, 24, PPC_A0, 0);
        ppc_bind_label(ctx, retry);
        ppc_mr(ctx, PPC_A0, 24);
        ppc_mr(ctx, PPC_A1, PPC_SP);
        ppc_li64(ctx, PPC_A2, 1);
        ppc_li64(ctx, PPC_R0, 3);
        ppc_syscall(ctx);
        ppc_cmpdi(ctx, PPC_A0, -4);
        ppc_bcond(ctx, 2, true, retry);
        ppc_bcond_zero(ctx, true, eof);
        ppc_cmpdi(ctx, PPC_A0, 0);
        ppc_bcond(ctx, 0, true, err);
        ppc_lbz(ctx, PPC_A0, PPC_SP, 0);
        ppc_b(ctx, done);
        ppc_bind_label(ctx, eof);
        ppc_li64(ctx, PPC_A0, (uint64_t)-1);
        ppc_b(ctx, done);
        ppc_bind_label(ctx, err);
        ppc_li64(ctx, PPC_A0, (uint64_t)-2);
        ppc_bind_label(ctx, done);
        ppc_ld(ctx, 24, PPC_SP, 8);
        ppc_sp_free(ctx, 16);
        return true;
    }
    if (strcmp(name, "read_input") == 0 && argc == 1) {
        ppc_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_bl(ctx, ctx->rt_read_input);
        return true;
    }
    if ((strcmp(name, "read_int") == 0 || strcmp(name, "read_long") == 0) && argc == 0) {
        ppc_bl(ctx, ctx->rt_read_int);
        return true;
    }
    if (strcmp(name, "read_double") == 0 && argc == 0) {
        ppc_bl(ctx, ctx->rt_read_double);
        return true;
    }
    return false;
}
