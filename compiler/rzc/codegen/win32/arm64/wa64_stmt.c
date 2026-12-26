#include "codegen/win32/arm64/wa64_internal.h"

void wa64_emit_init_agg(WA64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    TextBuffer *c = &ctx->code;
    int sz = shape_size(shape);
    for (int off = 0; off < sz; off += 8) {
        wa64_sub_fp(c, 1, base_off - off);
        wa64_b4(c, 0xF900003Fu);
    }
    if (init == NULL) {
        return;
    }
    if (init->kind == EXPRESSION_LIST) {
        if (shape->kind == TYPE_STRUCT) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(f->shape->kind)) {
                    wa64_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
                } else {
                    wa64_emit_expr(ctx, item);
                    wa64_emit_cast(ctx, item->type, f->shape->kind);
                    wa64_sub_fp(c, 1, base_off - f->offset);
                    wa64_store_x1(c, f->shape->kind);
                }
            }
        } else if (shape->kind == TYPE_ARRAY) {
            int esize = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(shape->element->kind)) {
                    wa64_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
                } else {
                    wa64_emit_expr(ctx, item);
                    wa64_emit_cast(ctx, item->type, shape->element->kind);
                    wa64_sub_fp(c, 1, base_off - i * esize);
                    wa64_store_x1(c, shape->element->kind);
                }
            }
        }
    }
}

void wa64_emit_assign(WA64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    wa64_emit_addr(ctx, target);
    wa64_push_x0(c);
    if (op == OP_ASSIGN) {
        wa64_emit_expr(ctx, rhs);
        wa64_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        wa64_emit_binary(ctx, &fake);
    }
    wa64_pop_x1(c);
    wa64_store_x1(c, target->type);
}

void wa64_emit_stmt(WA64Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    TextBuffer *c = &ctx->code;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                wa64_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            WA64Var *v = wa64_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) {
                return;
            }
            if (is_aggregate(stmt->declaration.symbol->type)) {
                wa64_emit_init_agg(ctx, v->offset, stmt->declaration.symbol->shape, stmt->declaration.initial);
            } else if (stmt->declaration.initial != NULL) {
                wa64_emit_expr(ctx, stmt->declaration.initial);
                wa64_emit_cast(ctx, stmt->declaration.initial->type, stmt->declaration.symbol->type);
                wa64_sub_fp(c, 1, v->offset);
                wa64_store_x1(c, stmt->declaration.symbol->type);
            } else {
                wa64_sub_fp(c, 1, v->offset);
                wa64_b4(c, 0xF900003Fu);
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            wa64_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            wa64_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            return;
        }
        case STATEMENT_CALL:
            wa64_emit_expr(ctx, stmt->call);
            return;
        case STATEMENT_IF: {
            int l_else = wa64_new_label(ctx);
            int l_end = wa64_new_label(ctx);
            wa64_emit_expr(ctx, stmt->if_statement.condition);
            wa64_b4(c, 0xF100001Fu);
            wa64_bcond(ctx, 0, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            wa64_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                wa64_b(ctx, l_end);
                wa64_bind_label(ctx, l_else);
                wa64_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            wa64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_WHILE: {
            int l_cond = wa64_new_label(ctx);
            int l_end = wa64_new_label(ctx);
            wa64_bind_label(ctx, l_cond);
            wa64_emit_expr(ctx, stmt->while_statement.condition);
            wa64_b4(c, 0xF100001Fu);
            wa64_bcond(ctx, 0, l_end);
            ctx->loops[ctx->loop_depth++] = (WA64Loop){l_end, l_cond};
            wa64_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            wa64_b(ctx, l_cond);
            wa64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) {
                wa64_emit_stmt(ctx, stmt->for_statement.initial);
            }
            int l_cond = wa64_new_label(ctx);
            int l_step = wa64_new_label(ctx);
            int l_end = wa64_new_label(ctx);
            wa64_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                wa64_emit_expr(ctx, stmt->for_statement.condition);
                wa64_b4(c, 0xF100001Fu);
                wa64_bcond(ctx, 0, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (WA64Loop){l_end, l_step};
            wa64_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            wa64_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) {
                wa64_emit_stmt(ctx, stmt->for_statement.step);
            }
            wa64_b(ctx, l_cond);
            wa64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                wa64_b(ctx, ctx->loops[ctx->loop_depth - 1].break_label);
            }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    wa64_b(ctx, ctx->loops[i].continue_label);
                    return;
                }
            }
            return;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                wa64_emit_expr(ctx, stmt->return_value);
                wa64_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
            }
            wa64_b(ctx, ctx->epilogue_label);
            return;
        default:
            return;
    }
}
