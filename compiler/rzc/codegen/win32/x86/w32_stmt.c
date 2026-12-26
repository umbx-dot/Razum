#include "codegen/win32/x86/w32_internal.h"

void w32_emit_stmt(W32Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    TextBuffer *c = &ctx->code;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                w32_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            W32Var *v = w32_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) {
                return;
            }
            if (is_aggregate(stmt->declaration.symbol->type)) {
                w32_emit_init_agg(ctx, v->offset, stmt->declaration.symbol->shape, stmt->declaration.initial);
            } else if (stmt->declaration.initial != NULL) {
                w32_emit_expr(ctx, stmt->declaration.initial);
                w32_emit_cast(ctx, stmt->declaration.initial->type, stmt->declaration.symbol->type);
                w32_lea_ebp(c, 1, v->offset);
                w32_store_at_ecx(c, stmt->declaration.symbol->type);
            } else {
                w32_lea_ebp(c, 1, v->offset);
                w32_b1(c, 0xC7); w32_b1(c, 0x01); w32_b4(c, 0);
                if (is_floating(stmt->declaration.symbol->type)) {
                    w32_b1(c, 0xC7); w32_b1(c, 0x41); w32_b1(c, 0x04); w32_b4(c, 0);
                }
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            w32_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            w32_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            return;
        }
        case STATEMENT_CALL:
            w32_emit_expr(ctx, stmt->call);
            return;
        case STATEMENT_IF: {
            int l_else = w32_new_label(ctx);
            int l_end = w32_new_label(ctx);
            w32_emit_expr(ctx, stmt->if_statement.condition);
            w32_b1(c, 0x85); w32_b1(c, 0xC0);
            w32_jcc(ctx, 4, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            w32_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                w32_jmp(ctx, l_end);
                w32_bind_label(ctx, l_else);
                w32_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            w32_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_WHILE: {
            int l_cond = w32_new_label(ctx);
            int l_end = w32_new_label(ctx);
            w32_bind_label(ctx, l_cond);
            w32_emit_expr(ctx, stmt->while_statement.condition);
            w32_b1(c, 0x85); w32_b1(c, 0xC0);
            w32_jcc(ctx, 4, l_end);
            ctx->loops[ctx->loop_depth++] = (W32Loop){l_end, l_cond};
            w32_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            w32_jmp(ctx, l_cond);
            w32_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_DO: {
            int l_top = w32_new_label(ctx);
            int l_cond = w32_new_label(ctx);
            int l_end = w32_new_label(ctx);
            w32_bind_label(ctx, l_top);
            ctx->loops[ctx->loop_depth++] = (W32Loop){l_end, l_cond};
            w32_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            w32_bind_label(ctx, l_cond);
            w32_emit_expr(ctx, stmt->while_statement.condition);
            w32_b1(c, 0x85); w32_b1(c, 0xC0);
            w32_jcc(ctx, 5, l_top);
            w32_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) {
                w32_emit_stmt(ctx, stmt->for_statement.initial);
            }
            int l_cond = w32_new_label(ctx);
            int l_step = w32_new_label(ctx);
            int l_end = w32_new_label(ctx);
            w32_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                w32_emit_expr(ctx, stmt->for_statement.condition);
                w32_b1(c, 0x85); w32_b1(c, 0xC0);
                w32_jcc(ctx, 4, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (W32Loop){l_end, l_step};
            w32_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            w32_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) {
                w32_emit_stmt(ctx, stmt->for_statement.step);
            }
            w32_jmp(ctx, l_cond);
            w32_bind_label(ctx, l_end);
            return;
        }
        case STATEMENT_SWITCH: {
            int l_end = w32_new_label(ctx);
            w32_emit_expr(ctx, stmt->switch_statement.value);
            w32_b1(c, 0x50);
            ctx->loops[ctx->loop_depth++] = (W32Loop){l_end, -1};
            const SwitchCase *def_c = NULL;
            for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
                const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
                if (sc->is_default) {
                    def_c = sc;
                    continue;
                }
                int l_body = w32_new_label(ctx);
                int l_next = w32_new_label(ctx);
                for (int v = 0; v < sc->values.count; v++) {
                    w32_emit_expr(ctx, LIST_AT(sc->values, Expression, v));
                    w32_b1(c, 0x39); w32_b1(c, 0x04); w32_b1(c, 0x24);
                    w32_jcc(ctx, 4, l_body);
                }
                w32_jmp(ctx, l_next);
                w32_bind_label(ctx, l_body);
                w32_emit_stmt(ctx, sc->body);
                w32_jmp(ctx, l_end);
                w32_bind_label(ctx, l_next);
            }
            if (def_c != NULL) {
                w32_emit_stmt(ctx, def_c->body);
            }
            ctx->loop_depth--;
            w32_bind_label(ctx, l_end);
            w32_add_esp(c, 4);
            return;
        }
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                w32_jmp(ctx, ctx->loops[ctx->loop_depth - 1].break_label);
            }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    w32_jmp(ctx, ctx->loops[i].continue_label);
                    return;
                }
            }
            return;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                w32_emit_expr(ctx, stmt->return_value);
                w32_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
            }
            w32_jmp(ctx, ctx->epilogue_label);
            return;
        default:
            return;
    }
}
