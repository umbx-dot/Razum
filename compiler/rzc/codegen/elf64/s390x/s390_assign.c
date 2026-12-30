#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_assign(S390Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    if (op == OP_ASSIGN && s390_is_slice(target->shape)) {
        s390_emit_addr(ctx, target);
        s390_push_r2(c);
        s390_emit_slice_expr(ctx, rhs);
        s390_pop_r(c, 4);
        s390_rxy(c, 0xE3, 0x24, 2, 0, 4, 0);
        s390_rxy(c, 0xE3, 0x24, 3, 0, 4, 8);
        return;
    }
    if (op == OP_ASSIGN && is_aggregate(target->type)) {
        if (owned_record(target->shape) && rhs->kind == EXPRESSION_CALL) {
            s390_emit_addr(ctx, target);
            s390_push_r2(c);
            s390_emit_record_call(ctx, rhs, 3, 0);
            s390_agfi(c, 15, 8);
            return;
        }
        s390_emit_addr(ctx, target);
        s390_push_r2(c);
        s390_emit_addr(ctx, rhs);
        s390_rre(c, 0xB904u, 3, 2);
        s390_pop_r2(c);
        s390_emit_copy_bytes(ctx, shape_size(target->shape));
        return;
    }
    s390_emit_addr(ctx, target);
    s390_push_r2(c);
    if (op == OP_ASSIGN) {
        s390_emit_expr(ctx, rhs);
        if (is_floating(target->type) && !is_floating(rhs->type)) {
            s390_rre(c, 0xB3A5u, 0, 2);
        } else if (!is_floating(target->type) && is_floating(rhs->type)) {
            s390_rrf(c, 0xB3A9u, 5, 0, 2, 0);
        }
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type, .shape = target->shape};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        s390_emit_binary(ctx, &fake);
    }
    s390_pop_r3(c);
    s390_store_r3(c, target->type);
}

void s390_emit_decl(S390Ctx *ctx, const Statement *stmt) {
    TextBuffer *c = &ctx->code;
    const Symbol *sym = stmt->declaration.symbol;
    S390Var *v = s390_find_var(ctx, sym);
    if (v == NULL) { return; }
    if (s390_is_slice(sym->shape) || stmt->declaration.array_view) {
        if (stmt->declaration.initial != NULL) {
            s390_emit_slice_expr(ctx, stmt->declaration.initial);
            s390_store_frame_g(c, 2, -v->offset);
            s390_store_frame_g(c, 3, -v->offset + 8);
        } else {
            s390_li64(c, 2, 0);
            s390_store_frame_g(c, 2, -v->offset);
            s390_store_frame_g(c, 2, -v->offset + 8);
        }
        return;
    }
    if (is_aggregate(sym->type)) {
        int sz = shape_size(sym->shape);
        if (owned_record(sym->shape) && stmt->declaration.initial != NULL &&
            stmt->declaration.initial->kind == EXPRESSION_CALL) {
            s390_emit_record_call(ctx, stmt->declaration.initial, 1, -v->offset);
            return;
        }
        s390_rre(c, 0xB904u, 2, 11);
        s390_agfi(c, 2, -v->offset);
        s390_emit_zero_bytes(ctx, sz);
        if (stmt->declaration.initial != NULL) {
            s390_emit_fill_aggregate(ctx, -v->offset, sym->shape, stmt->declaration.initial);
        }
        return;
    }
    if (stmt->declaration.initial != NULL) {
        s390_emit_expr(ctx, stmt->declaration.initial);
        if (is_floating(sym->type) && !is_floating(stmt->declaration.initial->type)) {
            s390_rre(c, 0xB3A5u, 0, 2);
        } else if (!is_floating(sym->type) && is_floating(stmt->declaration.initial->type)) {
            s390_rrf(c, 0xB3A9u, 5, 0, 2, 0);
        }
    } else if (sym->type == TYPE_STRING) {
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, "", 0));
    } else if (is_floating(sym->type)) {
        s390_larl_rodata(ctx, 2, s390_add_rodata8_be(ctx, 0.0));
        s390_rxy(c, 0xED, 0x65, 0, 0, 2, 0);
    } else {
        s390_li64(c, 2, 0);
    }
    s390_rre(c, 0xB904u, 3, 11);
    s390_agfi(c, 3, -v->offset);
    s390_store_r3(c, sym->type);
}
