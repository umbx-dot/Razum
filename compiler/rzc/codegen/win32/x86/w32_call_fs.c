#include "codegen/win32/x86/w32_internal.h"

bool w32_emit_call_fs(W32Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    if ((strcmp(name, "os__WriteFile") == 0 || strcmp(name, "os__AppendFile") == 0) &&
        expr->call.arguments.count == 2) {
        bool append = strcmp(name, "os__AppendFile") == 0;
        w32_b1(c, 0x6A); w32_b1(c, append ? 1 : 0);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_label(ctx, ctx->rt_write_file);
        w32_add_esp(c, 12);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 4, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot write file", 17));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_label(ctx, ctx->rt_read_file);
        w32_add_esp(c, 4);
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0x89); w32_b1(c, 0xC1);
        w32_b1(c, 0x58);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot read file", 16));
        w32_b1(c, 0x89); w32_b1(c, 0x01);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "", 0));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_b1(c, 0xC7); w32_b1(c, 0x01); w32_b4(c, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Exists") == 0 || strcmp(name, "os__IsDir") == 0 ||
         strcmp(name, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_GET_FILE_ATTRS);
        int no = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x83); w32_b1(c, 0xF8); w32_b1(c, 0xFF);
        w32_jcc(ctx, 4, no);
        if (strcmp(name, "os__IsDir") == 0) {
            w32_b1(c, 0xA8); w32_b1(c, 0x10);
            w32_jcc(ctx, 4, no);
        } else if (strcmp(name, "os__IsFile") == 0) {
            w32_b1(c, 0xA8); w32_b1(c, 0x10);
            w32_jcc(ctx, 5, no);
        }
        w32_mov_reg_imm32(c, 0, 1);
        w32_jmp(ctx, end);
        w32_bind_label(ctx, no);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x68); w32_b4(c, 0x80u);
        w32_b1(c, 0x6A); w32_b1(c, 0x03);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x6A); w32_b1(c, 0x03);
        w32_b1(c, 0x68); w32_b4(c, 0x80000000u);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_CREATE_FILE);
        int bad = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x83); w32_b1(c, 0xF8); w32_b1(c, 0xFF);
        w32_jcc(ctx, 4, bad);
        w32_b1(c, 0x50);
        w32_b1(c, 0x6A); w32_b1(c, 0x00);
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_GET_FILE_SIZE);
        w32_b1(c, 0x59);
        w32_b1(c, 0x50);
        w32_b1(c, 0x51);
        w32_call_iat(ctx, WIN_IAT_CLOSE_HANDLE);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0xC7); w32_b1(c, 0x00); w32_b4(c, 0);
        w32_b1(c, 0x58);
        w32_jmp(ctx, end);
        w32_bind_label(ctx, bad);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0x89); w32_b1(c, 0xC1);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot stat file", 16));
        w32_b1(c, 0x89); w32_b1(c, 0x01);
        w32_mov_reg_imm32(c, 0, (uint32_t)-1);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Rename") == 0 && expr->call.arguments.count == 2) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        w32_b1(c, 0x50);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_MOVE_FILE);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot rename path", 18));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__RemoveDir") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_REMOVE_DIR);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot remove directory", 23));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if (strcmp(name, "os__Remove") == 0 && expr->call.arguments.count == 1) {
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_DELETE_FILE);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot remove file", 18));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    if ((strcmp(name, "os__Mkdir") == 0 || strcmp(name, "os__MkdirAll") == 0) &&
        expr->call.arguments.count == 1) {
        w32_b1(c, 0x6A); w32_b1(c, 0);
        w32_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        w32_b1(c, 0x50);
        w32_call_iat(ctx, WIN_IAT_CREATE_DIR);
        int ok = w32_new_label(ctx);
        int end = w32_new_label(ctx);
        w32_b1(c, 0x85); w32_b1(c, 0xC0);
        w32_jcc(ctx, 5, ok);
        w32_mov_eax_rdata(ctx, w32_add_cstr(ctx, "cannot create directory", 23));
        w32_jmp(ctx, end);
        w32_bind_label(ctx, ok);
        w32_mov_reg_imm32(c, 0, 0);
        w32_bind_label(ctx, end);
        return true;
    }
    return false;
}
