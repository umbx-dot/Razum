#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_fs(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.target != NULL && !expr->call.target->is_library) { return false; }
    const char *nm = expr->call.name != NULL ? expr->call.name :
                     (expr->call.target != NULL ? expr->call.target->name : NULL);
    if (nm == NULL) { return false; }
    if (s390_emit_call_text(ctx, expr, nm)) { return true; }
    if ((strcmp(nm, "os__WriteFile") == 0 || strcmp(nm, "os__AppendFile") == 0) && expr->call.arguments.count == 2) {
        bool append = strcmp(nm, "os__AppendFile") == 0;
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_li64(c, 4, append ? 1 : 0);
        s390_brasl(ctx, ctx->rt_write_file);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 8, ok);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "cannot write file", 17));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    if (strcmp(nm, "os__ReadFile") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_read_file);
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 7, ok);
        s390_larl_rodata(ctx, 4, s390_add_cstr(ctx, "cannot read file", 16));
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "", 0));
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 4, 0);
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0);
        s390_bind_label(ctx, end);
        return true;
    }
    return false;
}
