#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

typedef struct {
    bool is_fp;
    bool is_pair;
} S390ArgKind;

static const Shape *call_param_shape(const Expression *expr, int i) {
    if (expr->call.target != NULL && i < expr->call.target->parameters.count) {
        return LIST_AT(expr->call.target->parameters, Parameter, i)->shape;
    }
    if (expr->call.callee != NULL && expr->call.callee->shape != NULL &&
        i < expr->call.callee->shape->parameters.count) {
        return LIST_AT(expr->call.callee->shape->parameters, Shape, i);
    }
    return LIST_AT(expr->call.arguments, Expression, i)->shape;
}

static bool emit_call_os_extra(S390Ctx *ctx, const Expression *expr, const char *nm) {
    TextBuffer *c = &ctx->code;
    if ((strcmp(nm, "__rz_go_spawn") == 0 || strcmp(nm, "__rz_coro_spawn") == 0) && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_brasl(ctx, ctx->rt_go_spawn);
        return true;
    }
    if ((strcmp(nm, "os__Exists") == 0 || strcmp(nm, "os__IsDir") == 0 || strcmp(nm, "os__IsFile") == 0) &&
        expr->call.arguments.count == 1) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_stat_kind);
        int yes = s390_new_label(ctx);
        int end = s390_new_label(ctx);
        if (strcmp(nm, "os__IsDir") == 0) {
            s390_li64(c, 3, 2); s390_rre(c, 0xB920u, 2, 3); s390_brcl(ctx, 8, yes);
        } else if (strcmp(nm, "os__IsFile") == 0) {
            s390_li64(c, 3, 1); s390_rre(c, 0xB920u, 2, 3); s390_brcl(ctx, 8, yes);
        } else {
            s390_rre(c, 0xB902u, 2, 2); s390_brcl(ctx, 7, yes);
        }
        s390_li64(c, 2, 0); s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, yes); s390_li64(c, 2, 1);
        s390_bind_label(ctx, end);
        return true;
    }
    if (strcmp(nm, "os__FileSize") == 0 && expr->call.arguments.count == 2) {
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        s390_brasl(ctx, ctx->rt_file_size); s390_push_r2(c);
        s390_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        s390_rre(c, 0xB904u, 3, 2); s390_pop_r2(c);
        int bad = s390_new_label(ctx); int end = s390_new_label(ctx);
        s390_rre(c, 0xB902u, 2, 2); s390_brcl(ctx, 4, bad);
        s390_li64(c, 4, 0); s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0); s390_brcl(ctx, 15, end);
        s390_bind_label(ctx, bad);
        s390_larl_rodata(ctx, 4, s390_add_cstr(ctx, "cannot stat file", 16));
        s390_rxy(c, 0xE3, 0x24, 4, 0, 3, 0); s390_li64(c, 2, (uint64_t)-1);
        s390_bind_label(ctx, end);
        return true;
    }
    return false;
}
static void emit_arg_slots(S390Ctx *ctx, const Expression *expr, int slot_mode, int32_t slot_disp) {
    TextBuffer *c = &ctx->code;
    int argc = expr->call.arguments.count;
    int total_slots = slot_mode != 0 ? 1 : 0;
    for (int i = 0; i < argc; i++) { total_slots += s390_is_slice(call_param_shape(expr, i)) ? 2 : 1; }
    S390ArgKind slots[64];
    int nslots = 0, fp_slots = 0, int_slots = 0;
    for (int i = 0; i < argc; i++) {
        const Expression *arg = LIST_AT(expr->call.arguments, Expression, i);
        const Shape *ps = call_param_shape(expr, i);
        if (s390_is_slice(ps)) {
            s390_emit_slice_expr(ctx, arg);
            s390_push_r2(c);
            s390_push_r(c, 3);
            if (nslots < 62) {
                slots[nslots++] = (S390ArgKind){false, false};
                slots[nslots++] = (S390ArgKind){false, true};
            }
            int_slots += 2;
        } else if (ps != NULL && is_floating(ps->kind)) {
            s390_emit_expr(ctx, arg);
            if (!is_floating(arg->type)) { s390_rre(c, 0xB3A5u, 0, 2); }
            s390_push_f0(c);
            if (nslots < 64) { slots[nslots++] = (S390ArgKind){true, false}; }
            fp_slots++;
        } else if (ps != NULL && is_aggregate(ps->kind)) {
            if (arg->type == TYPE_POINTER) { s390_emit_expr(ctx, arg); }
            else { s390_emit_addr(ctx, arg); }
            s390_push_r2(c);
            if (nslots < 64) { slots[nslots++] = (S390ArgKind){false, false}; }
            int_slots++;
        } else {
            s390_emit_expr(ctx, arg);
            if (is_floating(arg->type)) { s390_rrf(c, 0xB3A9u, 5, 0, 2, 0); }
            s390_push_r2(c);
            if (nslots < 64) { slots[nslots++] = (S390ArgKind){false, false}; }
            int_slots++;
        }
    }
    if (slot_mode == 1) {
        s390_rre(c, 0xB904u, 2, 11);
        s390_agfi(c, 2, slot_disp);
        s390_push_r2(c);
        if (nslots < 64) { slots[nslots++] = (S390ArgKind){false, false}; }
        int_slots++;
    } else if (slot_mode == 2) {
        s390_load_frame_g(c, 2, slot_disp);
        s390_push_r2(c);
        if (nslots < 64) { slots[nslots++] = (S390ArgKind){false, false}; }
        int_slots++;
    } else if (slot_mode == 3) {
        s390_rxy(c, 0xE3, 0x04, 2, 0, 15, (total_slots - 1) * 8);
        s390_push_r2(c);
        if (nslots < 64) { slots[nslots++] = (S390ArgKind){false, false}; }
        int_slots++;
    }

    int stack_bytes = (int_slots > 5 ? (int_slots - 5) : 0) * 8 + (fp_slots > 4 ? (fp_slots - 4) : 0) * 8;
    int push_bytes = total_slots * 8;
    if (expr->call.callee != NULL) {
        s390_emit_expr(ctx, expr->call.callee);
        s390_push_r2(c);
    }

    int callee_off = expr->call.callee != NULL ? 8 : 0;
    int stack_pos = 0;
    int ireg = 0;
    int freg = 0;
    int sidx = 0;
    if (stack_bytes > 0) {
        s390_agfi(c, 15, -stack_bytes);
    }
    for (int i = 0; i < nslots; i++) {
        int src_off = stack_bytes + callee_off + (nslots - 1 - i) * 8;
        if (slots[i].is_fp) {
            if (freg < 4) {
                s390_rxy(c, 0xED, 0x65, (uint8_t)(freg * 2), 0, 15, src_off);
                freg++;
            } else {
                s390_rxy(c, 0xE3, 0x04, 0, 0, 15, src_off);
                s390_rxy(c, 0xE3, 0x24, 0, 0, 15, stack_pos * 8);
                stack_pos++;
            }
        } else {
            if (ireg < 5) {
                s390_rxy(c, 0xE3, 0x04, (uint8_t)(2 + ireg), 0, 15, src_off);
                ireg++;
            } else {
                s390_rxy(c, 0xE3, 0x04, 0, 0, 15, src_off);
                s390_rxy(c, 0xE3, 0x24, 0, 0, 15, stack_pos * 8);
                stack_pos++;
            }
        }
        sidx++;
    }
    (void)sidx;
    if (expr->call.callee != NULL) {
        s390_rxy(c, 0xE3, 0x04, 1, 0, 15, stack_bytes);
        s390_be2(c, 0x0DE1u);
    } else {
        int lbl = s390_find_fn_label(ctx, expr->call.target);
        s390_brasl(ctx, lbl);
    }
    if (stack_bytes + callee_off + push_bytes > 0) {
        s390_agfi(c, 15, stack_bytes + callee_off + push_bytes);
    }
}

void s390_emit_record_call(S390Ctx *ctx, const Expression *expr, int slot_mode, int32_t slot_disp) {
    if (expr->call.callee == NULL) {
        const Function *target = expr->call.target;
        int lbl = target != NULL ? s390_find_fn_label(ctx, target) : -1;
        if (lbl < 0) { ctx->has_error = true; return; }
    }
    emit_arg_slots(ctx, expr, slot_mode, slot_disp);
}

void s390_emit_call(S390Ctx *ctx, const Expression *expr) {
    if (expr->call.is_slice) { s390_emit_subslice(ctx, expr); return; }
    if (expr->call.is_append) { s390_emit_append(ctx, expr); return; }
    if (expr->call.shrinks_array) { s390_emit_shrink(ctx, expr); return; }
    if (expr->call.map_keys != NULL) { s390_emit_map_lookup(ctx, expr); return; }
    if (s390_emit_call_io(ctx, expr) || s390_emit_call_fs(ctx, expr) || s390_emit_call_sys(ctx, expr)) {
        return;
    }
    const char *nm = expr->call.name != NULL ? expr->call.name :
                     (expr->call.target != NULL ? expr->call.target->name : NULL);
    if (nm != NULL && emit_call_os_extra(ctx, expr, nm)) { return; }
    s390_emit_record_call(ctx, expr, 0, 0);
}
