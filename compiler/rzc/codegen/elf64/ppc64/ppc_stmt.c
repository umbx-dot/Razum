#include "codegen/elf64/ppc64/ppc_internal.h"

void ppc_emit_defers(PPCCtx *ctx) {
    for (int i = ctx->defer_count - 1; i >= 0; i--) {
        ppc_emit_stmt(ctx, ctx->defers[i]);
    }
}

void ppc_emit_stmt(PPCCtx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    int32_t saved_sret = ctx->sret_cursor;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                ppc_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            break;
        case STATEMENT_DECLARATION: {
            PPCVar *v = ppc_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) { break; }
            if (ppc_is_slice(stmt->declaration.symbol->shape)) {
                ppc_emit_slice_value(ctx, stmt->declaration.initial);
                ppc_st_fp(ctx, PPC_A0, v->offset);
                ppc_st_fp(ctx, PPC_A1, v->offset - 8);
            } else if (is_aggregate(stmt->declaration.symbol->type)) {
                ppc_emit_init_agg(ctx, v->offset, stmt->declaration.symbol->shape, stmt->declaration.initial);
            } else if (stmt->declaration.initial != NULL) {
                ppc_emit_expr(ctx, stmt->declaration.initial);
                ppc_emit_cast(ctx, stmt->declaration.initial->type, stmt->declaration.symbol->type);
                ppc_sub_fp(ctx, PPC_A1, v->offset);
                ppc_store_a1(ctx, stmt->declaration.symbol->type);
            } else {
                ppc_li64(ctx, PPC_A0, 0);
                ppc_st_fp(ctx, PPC_A0, v->offset);
            }
            break;
        }
        case STATEMENT_ASSIGNMENT:
            ppc_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            break;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            ppc_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            break;
        }
        case STATEMENT_CALL:
            ppc_emit_expr(ctx, stmt->call);
            break;
        case STATEMENT_IF: {
            int l_else = ppc_new_label(ctx);
            int l_end = ppc_new_label(ctx);
            ppc_emit_expr(ctx, stmt->if_statement.condition);
            ppc_bcond_zero(ctx, true, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            ppc_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                ppc_b(ctx, l_end);
                ppc_bind_label(ctx, l_else);
                ppc_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            ppc_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_WHILE: {
            int l_cond = ppc_new_label(ctx);
            int l_end = ppc_new_label(ctx);
            ppc_bind_label(ctx, l_cond);
            ppc_emit_expr(ctx, stmt->while_statement.condition);
            ppc_bcond_zero(ctx, true, l_end);
            ctx->loops[ctx->loop_depth++] = (PPCLoop){l_end, l_cond};
            ppc_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            ppc_b(ctx, l_cond);
            ppc_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_DO: {
            int l_top = ppc_new_label(ctx);
            int l_cond = ppc_new_label(ctx);
            int l_end = ppc_new_label(ctx);
            ppc_bind_label(ctx, l_top);
            ctx->loops[ctx->loop_depth++] = (PPCLoop){l_end, l_cond};
            ppc_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            ppc_bind_label(ctx, l_cond);
            ppc_emit_expr(ctx, stmt->while_statement.condition);
            ppc_bcond_zero(ctx, false, l_top);
            ppc_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) {
                ppc_emit_stmt(ctx, stmt->for_statement.initial);
            }
            int l_cond = ppc_new_label(ctx);
            int l_step = ppc_new_label(ctx);
            int l_end = ppc_new_label(ctx);
            ppc_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                ppc_emit_expr(ctx, stmt->for_statement.condition);
                ppc_bcond_zero(ctx, true, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (PPCLoop){l_end, l_step};
            ppc_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            ppc_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) {
                ppc_emit_stmt(ctx, stmt->for_statement.step);
            }
            ppc_b(ctx, l_cond);
            ppc_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_SWITCH:
            ppc_emit_switch(ctx, stmt);
            break;
        case STATEMENT_DEFER:
            if (ctx->defer_count < 64) {
                ctx->defers[ctx->defer_count++] = stmt->defer_body;
            }
            break;
        case STATEMENT_MULTI_BIND:
            if (stmt->multi_bind.call != NULL) {
                ppc_emit_expr(ctx, stmt->multi_bind.call);
            }
            break;
        case STATEMENT_GO:
            if (stmt->go_statement.call != NULL) {
                ppc_emit_expr(ctx, stmt->go_statement.call);
            }
            break;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                ppc_b(ctx, ctx->loops[ctx->loop_depth - 1].break_label);
            }
            break;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    ppc_b(ctx, ctx->loops[i].continue_label);
                    break;
                }
            }
            break;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                if (ppc_is_sret(ctx->cur_fn->return_shape)) {
                    if (stmt->return_value->kind == EXPRESSION_CALL) {
                        ppc_emit_call_into(ctx, stmt->return_value, ctx->sret_off, true);
                    } else {
                        ppc_emit_addr(ctx, stmt->return_value);
                        ppc_mr(ctx, PPC_A1, PPC_A0);
                        ppc_ld_fp(ctx, PPC_A0, ctx->sret_off);
                        ppc_emit_copy_bytes(ctx, PPC_A0, PPC_A1, shape_size(ctx->cur_fn->return_shape));
                    }
                } else if (ppc_is_slice(ctx->cur_fn->return_shape)) {
                    ppc_emit_slice_value(ctx, stmt->return_value);
                } else {
                    ppc_emit_expr(ctx, stmt->return_value);
                    ppc_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
                }
            }
            ppc_emit_owner_drops(ctx, stmt->owner_drops);
            ppc_emit_defers(ctx);
            ppc_b(ctx, ctx->epilogue_label);
            break;
        case STATEMENT_ASM:
            break;
    }
    ctx->sret_cursor = saved_sret;
}
