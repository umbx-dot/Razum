#include "codegen/elf64/mips64/m64_internal.h"

#include <string.h>

static void m64_emit_nl_if(M64Ctx *ctx, bool nl) {
    if (!nl) { return; }
    m64_li64(ctx, M_A0, 1);
    m64_adr_rodata(ctx, M_A1, m64_add_cstr(ctx, "\n", 1));
    m64_li64(ctx, M_A2, 1);
    m64_jal(ctx, ctx->rt_write);
}

bool m64_emit_call_stdio(M64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "flush_output") == 0) { return true; }
    if (strcmp(name, "print_line") == 0 && argc == 0) { m64_emit_nl_if(ctx, true); return true; }
    if ((strcmp(name, "print_string") == 0 || strcmp(name, "write_string") == 0 ||
         strcmp(name, "write_formatted_text") == 0 || strcmp(name, "write_error") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, strcmp(name, "write_error") == 0 ? 2 : 1);
        m64_jal(ctx, ctx->rt_write_cstr);
        m64_emit_nl_if(ctx, strcmp(name, "print_string") == 0);
        return true;
    }
    if ((strcmp(name, "print_char") == 0 || strcmp(name, "write_char") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_push(ctx, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_mov(ctx, M_A1, M_SP);
        m64_li64(ctx, M_A2, 1);
        m64_jal(ctx, ctx->rt_write);
        m64_daddiu(ctx, M_SP, M_SP, 16);
        m64_emit_nl_if(ctx, strcmp(name, "print_char") == 0);
        return true;
    }
    if ((strcmp(name, "print_chars") == 0 || strcmp(name, "write_chars") == 0) && argc == 1) {
        m64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A2, M_V1);
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write);
        m64_emit_nl_if(ctx, strcmp(name, "print_chars") == 0);
        return true;
    }
    if ((strcmp(name, "print_long") == 0 || strcmp(name, "write_long") == 0 ||
         strcmp(name, "print_ulong") == 0 || strcmp(name, "write_ulong") == 0) && argc == 1) {
        bool uns = strstr(name, "ulong") != NULL;
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A1, M_V0);
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, uns ? ctx->rt_write_u64 : ctx->rt_write_i64);
        m64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if ((strcmp(name, "print_double") == 0 || strcmp(name, "write_double") == 0 ||
         strcmp(name, "print_float") == 0 || strcmp(name, "write_float") == 0) && argc == 1) {
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_li64(ctx, M_A0, 1);
        m64_jal(ctx, ctx->rt_write_f64);
        m64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if (strcmp(name, "read_input_byte") == 0 && argc == 1) {
        int retry = m64_new_label(ctx), eof = m64_new_label(ctx);
        int err = m64_new_label(ctx), done = m64_new_label(ctx);
        m64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_daddiu(ctx, M_SP, M_SP, -16);
        m64_sd(ctx, M_S0, M_SP, 8);
        m64_ld(ctx, M_S0, M_V0, 0);
        m64_bind_label(ctx, retry);
        m64_mov(ctx, M_A0, M_S0);
        m64_mov(ctx, M_A1, M_SP);
        m64_li64(ctx, M_A2, 1);
        m64_li64(ctx, M_V0, M64_SYS_READ);
        m64_syscall(ctx);
        m64_li64(ctx, M_T0, (uint64_t)-4);
        m64_bcmp(ctx, 0x04u, M_V0, M_T0, retry);
        m64_bcond_zero(ctx, true, eof);
        m64_bgez(ctx, M_V0, false, err);
        m64_lbu(ctx, M_V0, M_SP, 0);
        m64_b(ctx, done);
        m64_bind_label(ctx, eof);
        m64_li64(ctx, M_V0, (uint64_t)-1);
        m64_b(ctx, done);
        m64_bind_label(ctx, err);
        m64_li64(ctx, M_V0, (uint64_t)-2);
        m64_bind_label(ctx, done);
        m64_ld(ctx, M_S0, M_SP, 8);
        m64_daddiu(ctx, M_SP, M_SP, 16);
        return true;
    }
    if (strcmp(name, "read_input") == 0 && argc == 1) {
        m64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        m64_mov(ctx, M_A0, M_V0);
        m64_mov(ctx, M_A1, M_V1);
        m64_jal(ctx, ctx->rt_read_input);
        return true;
    }
    if ((strcmp(name, "read_int") == 0 || strcmp(name, "read_long") == 0) && argc == 0) {
        m64_jal(ctx, ctx->rt_read_int);
        return true;
    }
    if (strcmp(name, "read_double") == 0 && argc == 0) {
        m64_jal(ctx, ctx->rt_read_double);
        return true;
    }
    return false;
}
