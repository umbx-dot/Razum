#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

bool la64_emit_call_fs(LA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Exists") == 0 || strcmp(expr->call.name, "os__IsDir") == 0 ||
         strcmp(expr->call.name, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_stat_kind);
        int yes = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        if (strcmp(expr->call.name, "os__IsDir") == 0) {
            la64_li64(c, 5, 2);
            la64_b4(c, 0x5C000885u);
            la64_b(ctx, yes);
        } else if (strcmp(expr->call.name, "os__IsFile") == 0) {
            la64_li64(c, 5, 1);
            la64_b4(c, 0x5C000885u);
            la64_b(ctx, yes);
        } else {
            la64_b4(c, 0x58000880u);
            la64_b(ctx, yes);
        }
        la64_li64(c, 4, 0);
        la64_b(ctx, end);
        la64_bind_label(ctx, yes);
        la64_li64(c, 4, 1);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_bl(ctx, ctx->rt_file_size);
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        int bad = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x64000880u);
        la64_b(ctx, bad);
        la64_b4(c, 0x29C000A0u);
        la64_b(ctx, end);
        la64_bind_label(ctx, bad);
        la64_adr_rodata(ctx, 12, la64_add_cstr(ctx, "cannot stat file", 16));
        la64_b4(c, 0x29C000ACu);
        la64_li64(c, 4, (uint64_t)-1);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Rename") == 0 && expr->call.arguments.count == 2) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        la64_b4(c, 0x00150087u);
        la64_pop_a1(c);
        la64_li64(c, 4, (uint64_t)-100);
        la64_li64(c, 6, (uint64_t)-100);
        la64_li64(c, 8, 0);
        la64_li64(c, 11, 276);
        la64_b4(c, 0x002B0000u);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x60000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "cannot rename path", 18));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_li64(c, 4, 0);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Remove") == 0 || strcmp(expr->call.name, "os__RemoveDir") == 0) &&
        expr->call.arguments.count == 1) {
        bool is_dir = strcmp(expr->call.name, "os__RemoveDir") == 0;
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, (uint64_t)-100);
        la64_li64(c, 6, is_dir ? 0x200 : 0);
        la64_li64(c, 11, 35);
        la64_b4(c, 0x002B0000u);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x60000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, is_dir ? "cannot remove directory" : "cannot remove file", is_dir ? 23 : 18));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_li64(c, 4, 0);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL &&
        (strcmp(expr->call.name, "os__Mkdir") == 0 || strcmp(expr->call.name, "os__MkdirAll") == 0) &&
        expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_li64(c, 4, (uint64_t)-100);
        la64_li64(c, 6, 0755);
        la64_li64(c, 11, 34);
        la64_b4(c, 0x002B0000u);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x60000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "cannot create directory", 23));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_li64(c, 4, 0);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Getwd") == 0 && expr->call.arguments.count == 1) {
        la64_bl(ctx, ctx->rt_getwd);
        la64_push_a0(c);
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_b4(c, 0x00150085u);
        la64_pop_a0(c);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x58000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 12, la64_add_cstr(ctx, "cannot get working directory", 28));
        la64_b4(c, 0x29C000ACu);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "", 0));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_b4(c, 0x29C000A0u);
        la64_bind_label(ctx, end);
        return true;
    }
    if (expr->call.name != NULL && strcmp(expr->call.name, "os__Chdir") == 0 && expr->call.arguments.count == 1) {
        la64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        la64_li64(c, 11, 49);
        la64_b4(c, 0x002B0000u);
        int ok = la64_new_label(ctx);
        int end = la64_new_label(ctx);
        la64_b4(c, 0x60000880u);
        la64_b(ctx, ok);
        la64_adr_rodata(ctx, 4, la64_add_cstr(ctx, "cannot change directory", 23));
        la64_b(ctx, end);
        la64_bind_label(ctx, ok);
        la64_li64(c, 4, 0);
        la64_bind_label(ctx, end);
        return true;
    }
    return false;
}
