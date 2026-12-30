#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

static bool emit_call_atomics(S390Ctx *ctx, const Expression *expr, const char *nm) {
    TextBuffer *c = &ctx->code;
    if (strcmp(nm, "atomic_pause") == 0) { s390_mem_barrier(c); return true; }
    if (strcmp(nm, "atomic_load") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_rxy(c, 0xE3, 0x04, 2, 0, 2, 0);
        s390_mem_barrier(c);
        return true;
    }
    if (strcmp(nm, "atomic_store") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_pop_r3(c);
        s390_rxy(c, 0xE3, 0x24, 2, 0, 3, 0);
        s390_mem_barrier(c);
        return true;
    }
    if ((strcmp(nm, "atomic_add") == 0 || strcmp(nm, "atomic_exchange") == 0) && expr->call.arguments.count == 2) {
        bool is_add = strcmp(nm, "atomic_add") == 0;
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_rxy(c, 0xE3, 0x04, 2, 0, 3, 0);
        int loop = s390_new_label(ctx);
        s390_bind_label(ctx, loop);
        if (is_add) {
            s390_rre(c, 0xB904u, 5, 2);
            s390_rre(c, 0xB908u, 5, 4);
            s390_rsy(c, 0xEB, 0x30, 2, 5, 3, 0);
        } else {
            s390_rsy(c, 0xEB, 0x30, 2, 4, 3, 0);
        }
        s390_brcl(ctx, 7, loop);
        if (is_add) { s390_rre(c, 0xB904u, 2, 5); }
        return true;
    }
    if (strcmp(nm, "atomic_compare_exchange") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r2(c);
        s390_pop_r3(c);
        s390_rsy(c, 0xEB, 0x30, 2, 4, 3, 0);
        int ok = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        s390_brcl(ctx, 8, ok);
        s390_li64(c, 2, 0);
        s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, ok);
        s390_li64(c, 2, 1);
        s390_bind_label(ctx, end);
        return true;
    }
    return false;
}

bool s390_emit_call_sys(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->call.target != NULL && !expr->call.target->is_library) { return false; }
    const char *nm = expr->call.name != NULL ? expr->call.name :
                     (expr->call.target != NULL ? expr->call.target->name : NULL);
    if (nm == NULL) { return false; }
    if (emit_call_atomics(ctx, expr, nm) || s390_emit_call_futex(ctx, expr, nm)) { return true; }
    if ((strcmp(nm, "system_call") == 0 || strcmp(nm, "system_call6") == 0) && expr->call.arguments.count >= 5) {
        int argc = expr->call.arguments.count;
        bool save7 = argc >= 7;
        if (save7) { s390_push_r(c, 7); }
        for (int i = 0; i < argc; i++) {
            s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
            s390_push_r2(c);
        }
        for (int i = argc - 1; i >= 1; i--) {
            s390_pop_r(c, (uint8_t)(1 + i));
        }
        s390_pop_r(c, 1);
        s390_be2(c, 0x0A00u);
        if (save7) { s390_pop_r(c, 7); }
        return true;
    }
    if (strcmp(nm, "linux_read_clock") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_addr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_li64(c, 1, 260);
        s390_be2(c, 0x0A00u);
        return true;
    }
    if (strcmp(nm, "thread_clone") == 0 && expr->call.arguments.count == 3) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        s390_rre(c, 0xB904u, 4, 2);
        s390_pop_r3(c);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_thread_clone);
        return true;
    }
    if (strcmp(nm, "sqrt") == 0 && expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        if (!is_floating(LIST_AT(expr->call.arguments, Expression, 0)->type)) { s390_rre(c, 0xB3A5u, 0, 2); }
        s390_rre(c, 0xB315u, 0, 0);
        return true;
    }
    if ((strcmp(nm, "floor") == 0 || strcmp(nm, "ceil") == 0 || strcmp(nm, "trunc") == 0) &&
        expr->call.arguments.count == 1) {
        uint8_t m3 = strcmp(nm, "floor") == 0 ? 7 : strcmp(nm, "ceil") == 0 ? 6 : 5;
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        if (!is_floating(LIST_AT(expr->call.arguments, Expression, 0)->type)) { s390_rre(c, 0xB3A5u, 0, 2); }
        s390_rrf(c, 0xB35Fu, m3, 0, 0, 0);
        return true;
    }
    return false;
}
