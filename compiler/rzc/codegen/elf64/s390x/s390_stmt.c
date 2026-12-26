#include "codegen/elf64/s390x/s390_internal.h"

void s390_emit_assign(S390Ctx *ctx, const Expression *target, Operator op, const Expression *rhs) {
    TextBuffer *c = &ctx->code;
    s390_emit_addr(ctx, target);
    s390_push_r2(c);
    if (op == OP_ASSIGN) {
        s390_emit_expr(ctx, rhs);
    } else {
        Expression fake = {.kind = EXPRESSION_BINARY, .type = target->type};
        fake.binary.operator = op;
        fake.binary.operation = target->type;
        fake.binary.left = (Expression *)target;
        fake.binary.right = (Expression *)rhs;
        s390_emit_binary(ctx, &fake);
    }
    s390_pop_r3(c);
    s390_store_r3(c, target->type);
}

void s390_emit_stmt(S390Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    TextBuffer *c = &ctx->code;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                s390_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            S390Var *v = s390_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) { return; }
            if (is_aggregate(stmt->declaration.symbol->type)) {
                int sz = shape_size(stmt->declaration.symbol->shape);
                s390_li64(c, 2, 0);
                for (int off = 0; off < sz; off += 8) {
                    s390_rxy(c, 0xE3, 0x24, 2, 0, 11, -v->offset + off);
                }
            } else if (stmt->declaration.initial != NULL) {
                s390_emit_expr(ctx, stmt->declaration.initial);
                s390_rre(c, 0xB904u, 3, 11);
                s390_agfi(c, 3, -v->offset);
                s390_store_r3(c, stmt->declaration.symbol->type);
            } else {
                s390_li64(c, 2, 0);
                s390_rxy(c, 0xE3, 0x24, 2, 0, 11, -v->offset);
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            s390_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            s390_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            return;
        }
        case STATEMENT_CALL:
            s390_emit_expr(ctx, stmt->call);
            return;
        case STATEMENT_IF: {
            int l_else = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_emit_expr(ctx, stmt->if_statement.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 8, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            s390_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                s390_brcl(ctx, 15, l_end);
                s390_bind_label(ctx, l_else);
                s390_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_WHILE: {
            int l_cond = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_bind_label(ctx, l_cond);
            s390_emit_expr(ctx, stmt->while_statement.condition);
            s390_rre(c, 0xB902u, 2, 2);
            s390_brcl(ctx, 8, l_end);
            ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, l_cond};
            s390_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            s390_brcl(ctx, 15, l_cond);
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) {
                s390_emit_stmt(ctx, stmt->for_statement.initial);
            }
            int l_cond = s390_new_label(ctx);
            int l_step = s390_new_label(ctx);
            int l_end = s390_new_label(ctx);
            s390_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                s390_emit_expr(ctx, stmt->for_statement.condition);
                s390_rre(c, 0xB902u, 2, 2);
                s390_brcl(ctx, 8, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (S390Loop){l_end, l_step};
            s390_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            s390_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) {
                s390_emit_stmt(ctx, stmt->for_statement.step);
            }
            s390_brcl(ctx, 15, l_cond);
            s390_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) { s390_brcl(ctx, 15, ctx->loops[ctx->loop_depth - 1].break_label); }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    s390_brcl(ctx, 15, ctx->loops[i].continue_label);
                    return;
                }
            }
            return;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                s390_emit_expr(ctx, stmt->return_value);
            }
            s390_brcl(ctx, 15, ctx->epilogue_label);
            return;
        default:
            return;
    }
}
