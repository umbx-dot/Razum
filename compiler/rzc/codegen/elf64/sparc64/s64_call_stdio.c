#include "codegen/elf64/sparc64/s64_internal.h"

#include <string.h>

static void s64_emit_nl_if(S64Ctx *ctx, bool nl) {
    if (!nl) { return; }
    s64_li64(ctx, S_O0, 1);
    s64_adr_rodata(ctx, S_O1, s64_add_cstr(ctx, "\n", 1));
    s64_li64(ctx, S_O2, 1);
    s64_call(ctx, ctx->rt_write);
}

bool s64_emit_call_stdio(S64Ctx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "flush_output") == 0) { return true; }
    if (strcmp(name, "print_line") == 0 && argc == 0) { s64_emit_nl_if(ctx, true); return true; }
    if ((strcmp(name, "print_string") == 0 || strcmp(name, "write_string") == 0 ||
         strcmp(name, "write_formatted_text") == 0 || strcmp(name, "write_error") == 0) && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, strcmp(name, "write_error") == 0 ? 2 : 1);
        s64_call(ctx, ctx->rt_write_cstr);
        s64_emit_nl_if(ctx, strcmp(name, "print_string") == 0);
        return true;
    }
    if ((strcmp(name, "print_char") == 0 || strcmp(name, "write_char") == 0) && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_push(ctx, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_sp_addr(ctx, S_O1, 7);
        s64_li64(ctx, S_O2, 1);
        s64_call(ctx, ctx->rt_write);
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
        s64_emit_nl_if(ctx, strcmp(name, "print_char") == 0);
        return true;
    }
    if ((strcmp(name, "print_chars") == 0 || strcmp(name, "write_chars") == 0) && argc == 1) {
        s64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O2, S_O1);
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write);
        s64_emit_nl_if(ctx, strcmp(name, "print_chars") == 0);
        return true;
    }
    if ((strcmp(name, "print_long") == 0 || strcmp(name, "write_long") == 0 ||
         strcmp(name, "print_ulong") == 0 || strcmp(name, "write_ulong") == 0) && argc == 1) {
        bool uns = strstr(name, "ulong") != NULL;
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_mov(ctx, S_O1, S_O0);
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, uns ? ctx->rt_write_u64 : ctx->rt_write_i64);
        s64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if ((strcmp(name, "print_double") == 0 || strcmp(name, "write_double") == 0 ||
         strcmp(name, "print_float") == 0 || strcmp(name, "write_float") == 0) && argc == 1) {
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_li64(ctx, S_O0, 1);
        s64_call(ctx, ctx->rt_write_f64);
        s64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if (strcmp(name, "read_input_byte") == 0 && argc == 1) {
        int retry = s64_new_label(ctx), eof = s64_new_label(ctx);
        int err = s64_new_label(ctx), done = s64_new_label(ctx);
        s64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_alu_i(ctx, 0x04u, S_SP, S_SP, 16);
        s64_stx(ctx, S_O0, S_SP, S64_BIAS + 8);
        s64_bind_label(ctx, retry);
        s64_ldx(ctx, S_O0, S_SP, S64_BIAS + 8);
        s64_ldx(ctx, S_O0, S_O0, 0);
        s64_sp_addr(ctx, S_O1, 0);
        s64_li64(ctx, S_O2, 1);
        s64_li64(ctx, S_G1, S64_SYS_READ);
        s64_syscall(ctx);
        s64_li64(ctx, S_G2, (uint64_t)-4);
        s64_bcmp(ctx, 0x01u, S_O0, S_G2, retry);
        s64_bcond_zero(ctx, true, eof);
        s64_bcmp(ctx, 0x03u, S_O0, S_G0, err);
        s64_ld_i(ctx, 0x01u, S_O0, S_SP, S64_BIAS);
        s64_b(ctx, done);
        s64_bind_label(ctx, eof);
        s64_li64(ctx, S_O0, (uint64_t)-1);
        s64_b(ctx, done);
        s64_bind_label(ctx, err);
        s64_li64(ctx, S_O0, (uint64_t)-2);
        s64_bind_label(ctx, done);
        s64_alu_i(ctx, 0x00u, S_SP, S_SP, 16);
        return true;
    }
    if (strcmp(name, "read_input") == 0 && argc == 1) {
        s64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s64_call(ctx, ctx->rt_read_input);
        return true;
    }
    if ((strcmp(name, "read_int") == 0 || strcmp(name, "read_long") == 0) && argc == 0) {
        s64_call(ctx, ctx->rt_read_int);
        return true;
    }
    if (strcmp(name, "read_double") == 0 && argc == 0) {
        s64_call(ctx, ctx->rt_read_double);
        return true;
    }
    return false;
}
