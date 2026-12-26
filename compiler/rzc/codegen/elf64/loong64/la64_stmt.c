#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_assign(LA64Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    la64_emit_addr(ctx, target);
    la64_push_a0(c);
    if (op == OP_ASSIGN) {
        la64_emit_expr(ctx, rhs);
        la64_emit_cast(ctx, rhs->type, target->type);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        la64_emit_binary(ctx, &fake);
    }
    la64_pop_a1(c);
    la64_store_a1(c, target->type);
}

void la64_emit_init_agg(LA64Ctx *ctx, int32_t base_off, const Shape *shape, const Expression *init) {
    TextBuffer *c = &ctx->code;
    int sz = shape_size(shape);
    for (int off = 0; off < sz; off += 8) {
        la64_sub_fp(c, 5, base_off - off);
        la64_b4(c, 0x29C000A0u);
    }
    if (init != NULL && init->kind == EXPRESSION_LIST) {
        if (shape->kind == TYPE_STRUCT) {
            for (int i = 0; i < init->list.count && i < shape->structure->fields.count; i++) {
                const Field *f = LIST_AT(shape->structure->fields, Field, i);
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(f->shape->kind)) {
                    la64_emit_init_agg(ctx, base_off - f->offset, f->shape, item);
                } else {
                    la64_emit_expr(ctx, item);
                    la64_emit_cast(ctx, item->type, f->shape->kind);
                    la64_sub_fp(c, 5, base_off - f->offset);
                    la64_store_a1(c, f->shape->kind);
                }
            }
        } else if (shape->kind == TYPE_ARRAY) {
            int esize = shape_size(shape->element);
            for (int i = 0; i < init->list.count; i++) {
                const Expression *item = LIST_AT(init->list, Expression, i);
                if (is_aggregate(shape->element->kind)) {
                    la64_emit_init_agg(ctx, base_off - i * esize, shape->element, item);
                } else {
                    la64_emit_expr(ctx, item);
                    la64_emit_cast(ctx, item->type, shape->element->kind);
                    la64_sub_fp(c, 5, base_off - i * esize);
                    la64_store_a1(c, shape->element->kind);
                }
            }
        }
    }
}

void la64_emit_stmt(LA64Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    TextBuffer *c = &ctx->code;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                la64_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            LA64Var *v = la64_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) {
                return;
            }
            if (is_aggregate(stmt->declaration.symbol->type)) {
                la64_emit_init_agg(ctx, v->offset, stmt->declaration.symbol->shape, stmt->declaration.initial);
            } else if (stmt->declaration.initial != NULL) {
                la64_emit_expr(ctx, stmt->declaration.initial);
                la64_emit_cast(ctx, stmt->declaration.initial->type, stmt->declaration.symbol->type);
                la64_sub_fp(c, 5, v->offset);
                la64_store_a1(c, stmt->declaration.symbol->type);
            } else {
                la64_sub_fp(c, 5, v->offset);
                la64_b4(c, 0x29C000A0u);
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            la64_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            la64_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            return;
        }
        case STATEMENT_CALL:
            la64_emit_expr(ctx, stmt->call);
            return;
        case STATEMENT_IF: {
            int l_else = la64_new_label(ctx);
            int l_end = la64_new_label(ctx);
            la64_emit_expr(ctx, stmt->if_statement.condition);
            la64_bcond_zero(ctx, true, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            la64_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                la64_b(ctx, l_end);
                la64_bind_label(ctx, l_else);
                la64_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            la64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_WHILE: {
            int l_cond = la64_new_label(ctx);
            int l_end = la64_new_label(ctx);
            la64_bind_label(ctx, l_cond);
            la64_emit_expr(ctx, stmt->while_statement.condition);
            la64_bcond_zero(ctx, true, l_end);
            ctx->loops[ctx->loop_depth++] = (LA64Loop){l_end, l_cond};
            la64_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            la64_b(ctx, l_cond);
            la64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) {
                la64_emit_stmt(ctx, stmt->for_statement.initial);
            }
            int l_cond = la64_new_label(ctx);
            int l_step = la64_new_label(ctx);
            int l_end = la64_new_label(ctx);
            la64_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                la64_emit_expr(ctx, stmt->for_statement.condition);
                la64_bcond_zero(ctx, true, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (LA64Loop){l_end, l_step};
            la64_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            la64_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) {
                la64_emit_stmt(ctx, stmt->for_statement.step);
            }
            la64_b(ctx, l_cond);
            la64_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                la64_b(ctx, ctx->loops[ctx->loop_depth - 1].break_label);
            }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    la64_b(ctx, ctx->loops[i].continue_label);
                    return;
                }
            }
            return;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                la64_emit_expr(ctx, stmt->return_value);
                la64_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
            }
            la64_b(ctx, ctx->epilogue_label);
            return;
        default:
            return;
    }
}
