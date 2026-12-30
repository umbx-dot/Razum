#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

static void la64_emit_nl_if(LA64Ctx *ctx, bool nl) {
    if (!nl) { return; }
    TextBuffer *c = &ctx->code;
    la64_li64(c, 4, 1);
    la64_adr_rodata(ctx, 5, la64_add_cstr(ctx, "\n", 1));
    la64_li64(c, 6, 1);
    la64_bl(ctx, ctx->rt_write);
}

bool la64_emit_call_stdio(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    int argc = expr->call.arguments.count;
    if (strcmp(name, "flush_output") == 0) { return true; }
    if (strcmp(name, "print_line") == 0 && argc == 0) {
        la64_emit_nl_if(ctx, true);
        return true;
    }
    if ((strcmp(name, "print_string") == 0 || strcmp(name, "write_string") == 0 ||
         strcmp(name, "write_formatted_text") == 0 || strcmp(name, "write_error") == 0) && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, strcmp(name, "write_error") == 0 ? 2 : 1);
        la64_bl(ctx, ctx->rt_write_cstr);
        la64_emit_nl_if(ctx, strcmp(name, "print_string") == 0);
        return true;
    }
    if ((strcmp(name, "print_char") == 0 || strcmp(name, "write_char") == 0) && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_push_a0(c);
        la64_li64(c, 4, 1);
        la64_b4(c, 0x00150065u);
        la64_li64(c, 6, 1);
        la64_bl(ctx, ctx->rt_write);
        la64_b4(c, 0x02C04063u);
        la64_emit_nl_if(ctx, strcmp(name, "print_char") == 0);
        return true;
    }
    if ((strcmp(name, "print_chars") == 0 || strcmp(name, "write_chars") == 0) && argc == 1) {
        la64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x001500A6u);
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write);
        la64_emit_nl_if(ctx, strcmp(name, "print_chars") == 0);
        return true;
    }
    if ((strcmp(name, "print_long") == 0 || strcmp(name, "write_long") == 0 ||
         strcmp(name, "print_ulong") == 0 || strcmp(name, "write_ulong") == 0) && argc == 1) {
        bool uns = strstr(name, "ulong") != NULL;
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, 1);
        la64_bl(ctx, uns ? ctx->rt_write_u64 : ctx->rt_write_i64);
        la64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if ((strcmp(name, "print_double") == 0 || strcmp(name, "write_double") == 0 ||
         strcmp(name, "print_float") == 0 || strcmp(name, "write_float") == 0) && argc == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_li64(c, 4, 1);
        la64_bl(ctx, ctx->rt_write_f64);
        la64_emit_nl_if(ctx, strncmp(name, "print_", 6) == 0);
        return true;
    }
    if (strcmp(name, "read_input_byte") == 0 && argc == 1) {
        int retry = la64_new_label(ctx), eof = la64_new_label(ctx);
        int err = la64_new_label(ctx), done = la64_new_label(ctx);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x02FFC063u);
        la64_b4(c, 0x29C02077u);
        la64_b4(c, 0x28C00097u);
        la64_bind_label(ctx, retry);
        la64_b4(c, 0x001502E4u);
        la64_b4(c, 0x00150065u);
        la64_li64(c, 6, 1);
        la64_li64(c, 11, 63);
        la64_b4(c, 0x002B0000u);
        la64_li64(c, 12, (uint64_t)-4);
        la64_b4(c, 0x5C00088Cu);
        la64_b(ctx, retry);
        la64_b4(c, 0x58000880u);
        la64_b(ctx, eof);
        la64_b4(c, 0x64000880u);
        la64_b(ctx, err);
        la64_b4(c, 0x2A000064u);
        la64_b(ctx, done);
        la64_bind_label(ctx, eof);
        la64_li64(c, 4, (uint64_t)-1);
        la64_b(ctx, done);
        la64_bind_label(ctx, err);
        la64_li64(c, 4, (uint64_t)-2);
        la64_bind_label(ctx, done);
        la64_b4(c, 0x28C02077u);
        la64_b4(c, 0x02C04063u);
        return true;
    }
    if (strcmp(name, "read_input") == 0 && argc == 1) {
        la64_emit_slice_value(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_read_input);
        return true;
    }
    if ((strcmp(name, "read_int") == 0 || strcmp(name, "read_long") == 0) && argc == 0) {
        la64_bl(ctx, ctx->rt_read_int);
        return true;
    }
    if (strcmp(name, "read_double") == 0 && argc == 0) {
        la64_bl(ctx, ctx->rt_read_double);
        return true;
    }
    return false;
}
