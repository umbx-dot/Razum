#include "codegen/win32/arm64/wa64_internal.h"

bool wa64_emit_call_fs(WA64Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_push_x0(c);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_b4(c, 0xAA0003E1u);
        wa64_pop_x0(c);
        wa64_mov_imm(c, 2, append ? 1 : 0);
        wa64_bl(ctx, ctx->rt_write_file);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 0, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot write file", 17));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_bl(ctx, ctx->rt_read_file);
        wa64_push_x0(c);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_b4(c, 0xAA0003E1u);
        wa64_pop_x0(c);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 9, wa64_add_cstr(ctx, "cannot read file", 16));
        wa64_b4(c, 0xF9000029u);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "", 0));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_b4(c, 0xF900003Fu);
        wa64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Exists") == 0 || strcmp(name, "os__IsDir") == 0 ||
         strcmp(name, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_GET_FILE_ATTRS);
        int no = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0x3100041Fu);
        wa64_bcond(ctx, 0, no);
        if (strcmp(name, "os__IsDir") == 0) {
            wa64_b4(c, 0x721C001Fu);
            wa64_bcond(ctx, 0, no);
        } else if (strcmp(name, "os__IsFile") == 0) {
            wa64_b4(c, 0x721C001Fu);
            wa64_bcond(ctx, 1, no);
        }
        wa64_mov_imm(c, 0, 1);
        wa64_b(ctx, end);
        wa64_bind_label(ctx, no);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_mov_imm(c, 1, 0x80000000ULL);
        wa64_mov_imm(c, 2, 3);
        wa64_mov_imm(c, 3, 0);
        wa64_mov_imm(c, 4, 3);
        wa64_mov_imm(c, 5, 0x80);
        wa64_mov_imm(c, 6, 0);
        wa64_call_iat(ctx, WIN_IAT_CREATE_FILE);
        int bad = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xB100041Fu);
        wa64_bcond(ctx, 0, bad);
        wa64_push_x0(c);
        wa64_mov_imm(c, 1, 0);
        wa64_call_iat(ctx, WIN_IAT_GET_FILE_SIZE);
        wa64_pop_x1(c);
        wa64_push_x0(c);
        wa64_b4(c, 0xAA0103E0u);
        wa64_call_iat(ctx, WIN_IAT_CLOSE_HANDLE);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_b4(c, 0xF900001Fu);
        wa64_pop_x0(c);
        wa64_b(ctx, end);
        wa64_bind_label(ctx, bad);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_adr_rdata(ctx, 9, wa64_add_cstr(ctx, "cannot stat file", 16));
        wa64_b4(c, 0xF9000009u);
        wa64_mov_imm(c, 0, (uint64_t)-1);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Rename") == 0 && expr->call.arguments.count == 2) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_push_x0(c);
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        wa64_b4(c, 0xAA0003E1u);
        wa64_pop_x0(c);
        wa64_call_iat(ctx, WIN_IAT_MOVE_FILE);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot rename path", 18));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__RemoveDir") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_REMOVE_DIR);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot remove directory", 23));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Remove") == 0 && expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_call_iat(ctx, WIN_IAT_DELETE_FILE);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot remove file", 18));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Mkdir") == 0 || strcmp(name, "os__MkdirAll") == 0) &&
        expr->call.arguments.count == 1) {
        wa64_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        wa64_mov_imm(c, 1, 0);
        wa64_call_iat(ctx, WIN_IAT_CREATE_DIR);
        int ok = wa64_new_label(ctx);
        int end = wa64_new_label(ctx);
        wa64_b4(c, 0xF100001Fu);
        wa64_bcond(ctx, 1, ok);
        wa64_adr_rdata(ctx, 0, wa64_add_cstr(ctx, "cannot create directory", 23));
        wa64_b(ctx, end);
        wa64_bind_label(ctx, ok);
        wa64_mov_imm(c, 0, 0);
        wa64_bind_label(ctx, end);
        return true;
    }
    return false;
}
