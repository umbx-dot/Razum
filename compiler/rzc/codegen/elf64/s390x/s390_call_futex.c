#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_emit_call_futex(S390Ctx *ctx, const Expression *expr, const char *nm) {
    TextBuffer *c = &ctx->code;
    if (strcmp(nm, "futex_load") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rxy(c, 0xE3, 0x14, 2, 0, 2, 0);
        s390_mem_barrier(c);
        return true;
    }
    if (strcmp(nm, "futex_exchange") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_rxy(c, 0xE3, 0x14, 2, 0, 3, 0);
        int loop = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        s390_rs(c, 0xBA, 2, 4, 3, 0);
        s390_brcl(ctx, 7, loop);
        s390_rre(c, 0xB914u, 2, 2);
        return true;
    }
    if (strcmp(nm, "futex_compare_exchange") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r2(c);
        s390_pop_r3(c);
        s390_rs(c, 0xBA, 2, 4, 3, 0);
        s390_rre(c, 0xB914u, 2, 2);
        return true;
    }
    if (strcmp(nm, "futex_begin_wait") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_rxy(c, 0xE3, 0x14, 5, 0, 3, 4);
        int loop = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        s390_rre(c, 0xB904u, 4, 5);
        s390_agfi(c, 4, 1);
        s390_rs(c, 0xBA, 5, 4, 3, 4);
        s390_brcl(ctx, 7, loop);
        s390_mem_barrier(c);
        s390_rxy(c, 0xE3, 0x14, 2, 0, 3, 0);
        return true;
    }
    if (strcmp(nm, "futex_end_wait") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_rxy(c, 0xE3, 0x14, 5, 0, 3, 4);
        int loop = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        s390_rre(c, 0xB904u, 4, 5);
        s390_agfi(c, 4, -1);
        s390_rs(c, 0xBA, 5, 4, 3, 4);
        s390_brcl(ctx, 7, loop);
        return true;
    }
    if (strcmp(nm, "futex_advance_if_waiting") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rre(c, 0xB904u, 3, 2);
        s390_mem_barrier(c);
        s390_rxy(c, 0xE3, 0x14, 5, 0, 3, 4);
        int zero = s390_new_label(ctx);
        int done = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 5, 5);
        s390_brcl(ctx, 8, zero);
        s390_rxy(c, 0xE3, 0x14, 5, 0, 3, 0);
        int loop = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        s390_rre(c, 0xB904u, 4, 5);
        s390_agfi(c, 4, 1);
        s390_rs(c, 0xBA, 5, 4, 3, 0);
        s390_brcl(ctx, 7, loop);
        s390_li64(c, 2, 1);
        s390_brcl(ctx, 15, done);
        s390_bind_label(ctx, zero);
        s390_li64(c, 2, 0);
        s390_bind_label(ctx, done);
        return true;
    }
    return false;
}
