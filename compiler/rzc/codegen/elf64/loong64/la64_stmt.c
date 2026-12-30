#include "codegen/elf64/loong64/la64_internal.h"

void la64_emit_defers(LA64Ctx *ctx) {
    for (int i = ctx->defer_count - 1; i >= 0; i--) {
        la64_emit_stmt(ctx, ctx->defers[i]);
    }
}

void la64_emit_stmt(LA64Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    TextBuffer *c = &ctx->code;
    int32_t saved_sret = ctx->sret_cursor;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                la64_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            break;
        case STATEMENT_DECLARATION: {
            LA64Var *v = la64_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) { break; }
            if (la64_is_slice(stmt->declaration.symbol->shape)) {
                la64_emit_slice_value(ctx, stmt->declaration.initial);
                la64_st_fp(c, 4, v->offset);
                la64_st_fp(c, 5, v->offset - 8);
            } else if (is_aggregate(stmt->declaration.symbol->type)) {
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
            break;
        }
        case STATEMENT_ASSIGNMENT:
            la64_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            break;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            la64_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            break;
        }
        case STATEMENT_CALL:
            la64_emit_expr(ctx, stmt->call);
            break;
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
            break;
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
            break;
        }
        case STATEMENT_DO: {
            int l_top = la64_new_label(ctx);
            int l_cond = la64_new_label(ctx);
            int l_end = la64_new_label(ctx);
            la64_bind_label(ctx, l_top);
            ctx->loops[ctx->loop_depth++] = (LA64Loop){l_end, l_cond};
            la64_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            la64_bind_label(ctx, l_cond);
            la64_emit_expr(ctx, stmt->while_statement.condition);
            la64_bcond_zero(ctx, false, l_top);
            la64_bind_label(ctx, l_end);
            break;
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
            break;
        }
        case STATEMENT_SWITCH:
            la64_emit_switch(ctx, stmt);
            break;
        case STATEMENT_DEFER:
            if (ctx->defer_count < 64) {
                ctx->defers[ctx->defer_count++] = stmt->defer_body;
            }
            break;
        case STATEMENT_MULTI_BIND:
            if (stmt->multi_bind.call != NULL) {
                la64_emit_expr(ctx, stmt->multi_bind.call);
            }
            break;
        case STATEMENT_GO:
            if (stmt->go_statement.call != NULL) {
                la64_emit_expr(ctx, stmt->go_statement.call);
            }
            break;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                la64_b(ctx, ctx->loops[ctx->loop_depth - 1].break_label);
            }
            break;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) {
                    la64_b(ctx, ctx->loops[i].continue_label);
                    break;
                }
            }
            break;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                if (la64_is_sret(ctx->cur_fn->return_shape)) {
                    if (stmt->return_value->kind == EXPRESSION_CALL) {
                        la64_emit_call_into(ctx, stmt->return_value, ctx->sret_off, true);
                    } else {
                        la64_emit_addr(ctx, stmt->return_value);
                        la64_b4(c, 0x00150085u);
                        la64_ld_fp(c, 4, ctx->sret_off);
                        la64_emit_copy_bytes(ctx, 4, 5, shape_size(ctx->cur_fn->return_shape));
                    }
                } else if (la64_is_slice(ctx->cur_fn->return_shape)) {
                    la64_emit_slice_value(ctx, stmt->return_value);
                } else {
                    la64_emit_expr(ctx, stmt->return_value);
                    la64_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
                }
            }
            la64_emit_owner_drops(ctx, stmt->owner_drops);
            la64_emit_defers(ctx);
            la64_b(ctx, ctx->epilogue_label);
            break;
        case STATEMENT_ASM:
            break;
    }
    ctx->sret_cursor = saved_sret;
}
