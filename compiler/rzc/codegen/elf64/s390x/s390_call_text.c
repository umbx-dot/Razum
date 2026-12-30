#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_text(S390Ctx *ctx, const Expression *expr, const char *nm) {
    TextBuffer *c = &ctx->code;
    if (strcmp(nm, "length") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_strlen);
        return true;
    }
    if (strcmp(nm, "compare") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_strcmp);
        return true;
    }
    if ((strcmp(nm, "copy") == 0 || strcmp(nm, "concat") == 0) && expr->call.arguments.count == 2) {
        bool is_cat = strcmp(nm, "concat") == 0;
        s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_push_r(c, 3);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, is_cat ? ctx->rt_text_concat : ctx->rt_text_copy);
        return true;
    }
    if ((strcmp(nm, "int_to_text") == 0 || strcmp(nm, "ulong_to_text") == 0) && expr->call.arguments.count == 2) {
        bool is_u = strcmp(nm, "ulong_to_text") == 0;
        s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_push_r(c, 3);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, is_u ? ctx->rt_text_from_uint : ctx->rt_text_from_int);
        return true;
    }
    if (strcmp(nm, "double_to_text") == 0 && expr->call.arguments.count == 2) {
        s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_push_r(c, 3);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_text_from_double);
        return true;
    }
    if (strcmp(nm, "parse_int") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_text_parse_int);
        return true;
    }
    if (strcmp(nm, "parse_double") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_text_parse_double);
        return true;
    }
    if (strcmp(nm, "find_char") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_rxy(c, 0xE3, 0x04, 2, 0, 15, 8);
        s390_brasl(ctx, ctx->rt_strlen);
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r(c, 4);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_find_byte);
        return true;
    }
    if (strcmp(nm, "text_find_byte") == 0 && expr->call.arguments.count == 2) {
        s390_emit_slice_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_push_r(c, 3);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_find_byte);
        return true;
    }
    if (strcmp(nm, "http_find") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_find_byte);
        return true;
    }
    if ((strcmp(nm, "file_copy_bytes") == 0 || strcmp(nm, "http_copy") == 0) && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_memcpy);
        return true;
    }
    if (strcmp(nm, "json_ascii_end") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_json_ascii_end);
        return true;
    }
    if (strcmp(nm, "gui_fill_pixels") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_fill_u32);
        return true;
    }
    if (strcmp(nm, "gui_wl_copy_pixels") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_copy_u32);
        return true;
    }
    if (strcmp(nm, "aes_cpu_features") == 0 || strcmp(nm, "sha256_cpu_features") == 0) {
        s390_li64(c, 2, 0);
        return true;
    }
    if (strcmp(nm, "aes_encrypt_hardware") == 0 || strcmp(nm, "gcm_multiply_hardware") == 0 ||
        strcmp(nm, "gcm_ctr_hardware") == 0 || strcmp(nm, "gcm_ghash_hardware") == 0 ||
        strcmp(nm, "gcm_table_hardware") == 0 || strcmp(nm, "gcm_seal_hardware") == 0 ||
        strcmp(nm, "gcm_seal_vaes_hardware") == 0 || strcmp(nm, "sha256_blocks_hardware") == 0) {
        return true;
    }
    return false;
}
