#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_addr(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    if (expr->kind == EXPRESSION_NAME) {
        const Symbol *sym = expr->name.symbol;
        if (sym->kind == SYMBOL_GLOBAL) {
            s390_larl_data(ctx, 2, s390_find_glob_off(ctx, sym->global));
            return;
        }
        S390Var *v = s390_find_var(ctx, sym);
        if (v != NULL) {
            if (v->is_ref) {
                s390_load_frame_g(c, 2, -v->offset);
            } else {
                s390_rre(c, 0xB904u, 2, 11);
                s390_agfi(c, 2, -v->offset);
            }
            return;
        }
        ctx->has_error = true;
        return;
    }
    if (expr->kind == EXPRESSION_DEREF) {
        s390_emit_expr(ctx, expr->unary.operand);
        return;
    }
    if (expr->kind == EXPRESSION_FIELD) {
        if (expr->field.base->type == TYPE_POINTER) {
            s390_emit_expr(ctx, expr->field.base);
        } else {
            s390_emit_addr(ctx, expr->field.base);
        }
        if (expr->field.field != NULL && expr->field.field->offset != 0) {
            s390_agfi(c, 2, expr->field.field->offset);
        }
        return;
    }
    if (expr->kind == EXPRESSION_INDEX) {
        const Shape *bs = expr->index.base->shape;
        if (bs != NULL && bs->kind == TYPE_ARRAY && bs->count >= 0) {
            s390_emit_addr(ctx, expr->index.base);
        } else if (s390_is_slice(bs)) {
            s390_emit_slice_expr(ctx, expr->index.base);
        } else {
            s390_emit_expr(ctx, expr->index.base);
        }
        s390_push_r2(c);
        s390_emit_expr(ctx, expr->index.index);
        int esize = expr->shape != NULL ? shape_size(expr->shape) : type_info(expr->type)->size;
        if (esize > 1) {
            if (ctx->program->optimize && ((uint32_t)esize & ((uint32_t)esize - 1u)) == 0u) {
                int sh = 0;
                uint32_t t = (uint32_t)esize;
                while (t > 1u) { t >>= 1; sh++; }
                s390_rsy(c, 0xEB, 0x0D, 2, 2, 0, sh);
            } else {
                s390_li64(c, 4, (uint64_t)esize);
                s390_rre(c, 0xB90Cu, 2, 4);
            }
        }
        s390_pop_r3(c);
        s390_rre(c, 0xB908u, 2, 3);
        return;
    }
    if (expr->kind == EXPRESSION_STRING) {
        s390_larl_rodata(ctx, 2, s390_add_cstr(ctx, expr->string.bytes, expr->string.length));
        return;
    }
    if (expr->kind == EXPRESSION_LIST || expr->kind == EXPRESSION_NEW) {
        s390_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CALL) {
        if (s390_is_slice(expr->shape)) { s390_emit_slice_expr(ctx, expr); return; }
        s390_emit_expr(ctx, expr);
        return;
    }
    if (expr->kind == EXPRESSION_CONDITIONAL) {
        int lf = s390_new_label(ctx);
        int le = s390_new_label(ctx);
        s390_emit_expr(ctx, expr->conditional.condition);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, 8, lf);
        s390_emit_addr(ctx, expr->conditional.when_true);
        s390_brcl(ctx, 15, le);
        s390_bind_label(ctx, lf);
        s390_emit_addr(ctx, expr->conditional.when_false);
        s390_bind_label(ctx, le);
        return;
    }
    if (expr->kind == EXPRESSION_CAST) {
        s390_emit_expr(ctx, expr);
        return;
    }
    ctx->has_error = true;
}

static void emit_fp_binary(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    Operator op = expr->binary.operator;
    s390_emit_expr(ctx, expr->binary.left);
    if (!is_floating(expr->binary.left->type)) { s390_rre(c, 0xB3A5u, 0, 2); }
    s390_push_f0(c);
    s390_emit_expr(ctx, expr->binary.right);
    if (!is_floating(expr->binary.right->type)) { s390_rre(c, 0xB3A5u, 0, 2); }
    s390_be2(c, 0x2840u);
    s390_pop_f2(c);
    s390_be2(c, 0x2802u);
    s390_be2(c, 0x2824u);
    switch (op) {
        case OP_ADD: s390_rre(c, 0xB31Au, 0, 2); return;
        case OP_SUBTRACT: s390_rre(c, 0xB31Bu, 0, 2); return;
        case OP_MULTIPLY: s390_rre(c, 0xB31Cu, 0, 2); return;
        case OP_DIVIDE: s390_rre(c, 0xB31Du, 0, 2); return;
        default: {
            s390_rre(c, 0xB319u, 0, 2);
            uint8_t mask = op == OP_EQUAL ? 8 : op == OP_NOT_EQUAL ? 7 : op == OP_LESS ? 4 :
                           op == OP_LESS_EQUAL ? 12 : op == OP_GREATER ? 2 : 10;
            int lt = s390_new_label(ctx);
            int le = s390_new_label(ctx);
            s390_brcl(ctx, mask, lt);
            s390_li64(c, 2, 0);
            s390_brcl(ctx, 15, le);
            s390_bind_label(ctx, lt);
            s390_li64(c, 2, 1);
            s390_bind_label(ctx, le);
            return;
        }
    }
}

void s390_emit_binary(S390Ctx *ctx, const Expression *expr) {
    TextBuffer *c = &ctx->code;
    Operator op = expr->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        int l_short = s390_new_label(ctx);
        int l_end = s390_new_label(ctx);
        s390_emit_expr(ctx, expr->binary.left);
        s390_rre(c, 0xB902u, 2, 2);
        s390_brcl(ctx, op == OP_AND ? 8 : 7, l_short);
        s390_emit_expr(ctx, expr->binary.right);
        s390_rre(c, 0xB902u, 2, 2);
        int l_z = s390_new_label(ctx);
        s390_brcl(ctx, 8, l_z);
        s390_li64(c, 2, 1);
        s390_brcl(ctx, 15, l_end);
        s390_bind_label(ctx, l_z);
        s390_li64(c, 2, 0);
        s390_brcl(ctx, 15, l_end);
        s390_bind_label(ctx, l_short);
        s390_li64(c, 2, op == OP_AND ? 0 : 1);
        s390_bind_label(ctx, l_end);
        return;
    }
    ValueType ot = expr->binary.operation;
    if (is_floating(ot)) {
        emit_fp_binary(ctx, expr);
        return;
    }
    bool uns = s390_is_unsigned(ot);
    s390_emit_expr(ctx, expr->binary.left);
    s390_push_r2(c);
    s390_emit_expr(ctx, expr->binary.right);
    s390_rre(c, 0xB904u, 3, 2);
    s390_pop_r2(c);
    switch (op) {
        case OP_ADD: s390_rre(c, 0xB908u, 2, 3); break;
        case OP_SUBTRACT: s390_rre(c, 0xB909u, 2, 3); break;
        case OP_MULTIPLY: s390_rre(c, 0xB90Cu, 2, 3); break;
        case OP_DIVIDE:
        case OP_REMAINDER:
            s390_rre(c, 0xB904u, 5, 2);
            if (uns) {
                s390_li64(c, 4, 0);
                s390_rre(c, 0xB987u, 4, 3);
            } else {
                s390_rre(c, 0xB90Du, 4, 3);
            }
            s390_rre(c, 0xB904u, 2, op == OP_REMAINDER ? 4 : 5);
            break;
        case OP_BIT_AND: s390_rre(c, 0xB980u, 2, 3); break;
        case OP_BIT_OR: s390_rre(c, 0xB981u, 2, 3); break;
        case OP_BIT_XOR: s390_rre(c, 0xB982u, 2, 3); break;
        case OP_SHIFT_LEFT: s390_rsy(c, 0xEB, 0x0D, 2, 2, 3, 0); break;
        case OP_SHIFT_RIGHT: s390_rsy(c, 0xEB, uns ? 0x0C : 0x0A, 2, 2, 3, 0); break;
        default: {
            s390_rre(c, uns ? 0xB921u : 0xB920u, 2, 3);
            uint8_t mask = op == OP_EQUAL ? 8 : op == OP_NOT_EQUAL ? 7 : op == OP_LESS ? 4 :
                           op == OP_LESS_EQUAL ? 12 : op == OP_GREATER ? 2 : 10;
            int l_t = s390_new_label(ctx);
            int l_e = s390_new_label(ctx);
            s390_brcl(ctx, mask, l_t);
            s390_li64(c, 2, 0);
            s390_brcl(ctx, 15, l_e);
            s390_bind_label(ctx, l_t);
            s390_li64(c, 2, 1);
            s390_bind_label(ctx, l_e);
            return;
        }
    }
    if (s390_is_narrow_int(expr->type)) {
        s390_narrow_r2(c, expr->type);
    }
}
