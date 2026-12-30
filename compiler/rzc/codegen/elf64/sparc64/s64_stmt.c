#include "codegen/elf64/sparc64/s64_internal.h"

void s64_emit_defers(S64Ctx *ctx) {
    for (int i = ctx->defer_count - 1; i >= 0; i--) {
        s64_emit_stmt(ctx, ctx->defers[i]);
    }
}

void s64_emit_stmt(S64Ctx *ctx, const Statement *stmt) {
    if (stmt == NULL) { return; }
    int32_t saved_sret = ctx->sret_cursor;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                s64_emit_stmt(ctx, LIST_AT(stmt->block, Statement, i));
            }
            break;
        case STATEMENT_DECLARATION: {
            S64Var *v = s64_find_var(ctx, stmt->declaration.symbol);
            if (v == NULL) { break; }
            if (s64_is_slice(stmt->declaration.symbol->shape)) {
                s64_emit_slice_value(ctx, stmt->declaration.initial);
                s64_st_fp(ctx, S_O0, v->offset);
                s64_st_fp(ctx, S_O1, v->offset - 8);
            } else if (is_aggregate(stmt->declaration.symbol->type)) {
                s64_emit_init_agg(ctx, v->offset, stmt->declaration.symbol->shape, stmt->declaration.initial);
            } else if (stmt->declaration.initial != NULL) {
                s64_emit_expr(ctx, stmt->declaration.initial);
                s64_emit_cast(ctx, stmt->declaration.initial->type, stmt->declaration.symbol->type);
                s64_sub_fp(ctx, S_O1, v->offset);
                s64_store_o1(ctx, stmt->declaration.symbol->type);
            } else {
                s64_st_fp(ctx, S_G0, v->offset);
            }
            break;
        }
        case STATEMENT_ASSIGNMENT:
            s64_emit_assign(ctx, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            break;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            s64_emit_assign(ctx, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            break;
        }
        case STATEMENT_CALL:
            s64_emit_expr(ctx, stmt->call);
            break;
        case STATEMENT_IF: {
            int l_else = s64_new_label(ctx), l_end = s64_new_label(ctx);
            s64_emit_expr(ctx, stmt->if_statement.condition);
            s64_bcond_zero(ctx, true, stmt->if_statement.else_branch != NULL ? l_else : l_end);
            s64_emit_stmt(ctx, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                s64_b(ctx, l_end);
                s64_bind_label(ctx, l_else);
                s64_emit_stmt(ctx, stmt->if_statement.else_branch);
            }
            s64_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_WHILE: {
            int l_cond = s64_new_label(ctx), l_end = s64_new_label(ctx);
            s64_bind_label(ctx, l_cond);
            s64_emit_expr(ctx, stmt->while_statement.condition);
            s64_bcond_zero(ctx, true, l_end);
            ctx->loops[ctx->loop_depth++] = (S64Loop){l_end, l_cond};
            s64_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            s64_b(ctx, l_cond);
            s64_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_DO: {
            int l_top = s64_new_label(ctx), l_cond = s64_new_label(ctx), l_end = s64_new_label(ctx);
            s64_bind_label(ctx, l_top);
            ctx->loops[ctx->loop_depth++] = (S64Loop){l_end, l_cond};
            s64_emit_stmt(ctx, stmt->while_statement.body);
            ctx->loop_depth--;
            s64_bind_label(ctx, l_cond);
            s64_emit_expr(ctx, stmt->while_statement.condition);
            s64_bcond_zero(ctx, false, l_top);
            s64_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_FOR: {
            if (stmt->for_statement.initial != NULL) { s64_emit_stmt(ctx, stmt->for_statement.initial); }
            int l_cond = s64_new_label(ctx), l_step = s64_new_label(ctx), l_end = s64_new_label(ctx);
            s64_bind_label(ctx, l_cond);
            if (stmt->for_statement.condition != NULL) {
                s64_emit_expr(ctx, stmt->for_statement.condition);
                s64_bcond_zero(ctx, true, l_end);
            }
            ctx->loops[ctx->loop_depth++] = (S64Loop){l_end, l_step};
            s64_emit_stmt(ctx, stmt->for_statement.body);
            ctx->loop_depth--;
            s64_bind_label(ctx, l_step);
            if (stmt->for_statement.step != NULL) { s64_emit_stmt(ctx, stmt->for_statement.step); }
            s64_b(ctx, l_cond);
            s64_bind_label(ctx, l_end);
            break;
        }
        case STATEMENT_SWITCH:
            s64_emit_switch(ctx, stmt);
            break;
        case STATEMENT_DEFER:
            if (ctx->defer_count < 64) { ctx->defers[ctx->defer_count++] = stmt->defer_body; }
            break;
        case STATEMENT_MULTI_BIND:
            if (stmt->multi_bind.call != NULL) { s64_emit_expr(ctx, stmt->multi_bind.call); }
            break;
        case STATEMENT_GO:
            if (stmt->go_statement.call != NULL) { s64_emit_expr(ctx, stmt->go_statement.call); }
            break;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) { s64_b(ctx, ctx->loops[ctx->loop_depth - 1].break_label); }
            break;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_label >= 0) { s64_b(ctx, ctx->loops[i].continue_label); break; }
            }
            break;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                if (s64_is_sret(ctx->cur_fn->return_shape)) {
                    if (stmt->return_value->kind == EXPRESSION_CALL) {
                        s64_emit_call_into(ctx, stmt->return_value, ctx->sret_off, true);
                    } else {
                        s64_emit_addr(ctx, stmt->return_value);
                        s64_mov(ctx, S_O1, S_O0);
                        s64_ld_fp(ctx, S_O0, ctx->sret_off);
                        s64_emit_copy_bytes(ctx, S_O0, S_O1, shape_size(ctx->cur_fn->return_shape));
                    }
                } else if (s64_is_slice(ctx->cur_fn->return_shape)) {
                    s64_emit_slice_value(ctx, stmt->return_value);
                } else {
                    s64_emit_expr(ctx, stmt->return_value);
                    s64_emit_cast(ctx, stmt->return_value->type, ctx->cur_fn->return_type);
                }
            }
            s64_emit_owner_drops(ctx, stmt->owner_drops);
            s64_emit_defers(ctx);
            s64_b(ctx, ctx->epilogue_label);
            break;
        case STATEMENT_ASM:
            break;
    }
    ctx->sret_cursor = saved_sret;
}
