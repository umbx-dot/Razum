#include "codegen/wasm_next/wn_internal.h"

void wn_emit_defers(WnCtx *ctx, TextBuffer *c) {
    int saved = ctx->defer_count;
    ctx->defer_count = 0;
    for (int i = saved - 1; i >= 0; i--) {
        wn_emit_stmt(ctx, c, ctx->defers[i]);
    }
    ctx->defer_count = saved;
}

static void emit_cond(WnCtx *ctx, TextBuffer *c, const Expression *cond) {
    wn_emit_expr(ctx, c, cond);
    if (wn_val_t(ctx, cond->type) == WN_I64) { wn_i64_const(c, 0); wn_byte(c, 0x52); }
}

void wn_emit_stmt(WnCtx *ctx, TextBuffer *c, const Statement *stmt) {
    if (stmt == NULL) { return; }
    int32_t saved_sret = ctx->sret_cursor;
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) { wn_emit_stmt(ctx, c, LIST_AT(stmt->block, Statement, i)); }
            break;
        case STATEMENT_DECLARATION: {
            const Symbol *sym = stmt->declaration.symbol;
            WnVar *v = wn_find_var(ctx, sym);
            if (v == NULL) { break; }
            if (v->on_stack) {
                if (is_aggregate(sym->type)) { wn_emit_init_agg(ctx, c, ctx->frame_base_local, v->stack_offset, sym->shape, stmt->declaration.initial); }
                else {
                    wn_get(c, ctx->frame_base_local);
                    if (stmt->declaration.initial != NULL) {
                        wn_emit_expr(ctx, c, stmt->declaration.initial);
                        wn_emit_cast(ctx, c, stmt->declaration.initial->type, sym->type);
                    } else { wn_zero_const(c, wn_val_t(ctx, sym->type)); }
                    wn_emit_store(ctx, c, sym->type, (uint64_t)v->stack_offset);
                }
            } else if (v->is_slice) {
                wn_emit_slice(ctx, c, stmt->declaration.initial);
                wn_set(c, v->extra_index); wn_set(c, v->local_index);
            } else if (stmt->declaration.initial != NULL) {
                wn_emit_expr(ctx, c, stmt->declaration.initial);
                wn_emit_cast(ctx, c, stmt->declaration.initial->type, sym->type);
                wn_set(c, v->local_index);
            }
            break;
        }
        case STATEMENT_ASSIGNMENT: wn_emit_assign(ctx, c, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value); break;
        case STATEMENT_INCREMENT: {
            Expression one = {.kind = EXPRESSION_INT, .type = stmt->increment.target->type};
            one.int_literal.value = 1;
            wn_emit_assign(ctx, c, stmt->increment.target, stmt->increment.is_increment ? OP_ADD : OP_SUBTRACT, &one);
            break;
        }
        case STATEMENT_CALL:
            wn_emit_expr(ctx, c, stmt->call);
            if (wn_is_slice(stmt->call->shape)) { wn_byte(c, 0x1A); wn_byte(c, 0x1A); }
            else if (stmt->call->type != TYPE_VOID) { wn_byte(c, 0x1A); }
            break;
        case STATEMENT_IF:
            emit_cond(ctx, c, stmt->if_statement.condition);
            wn_byte(c, 0x04); wn_byte(c, WN_VOID); ctx->block_depth++;
            wn_emit_stmt(ctx, c, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) { wn_byte(c, 0x05); wn_emit_stmt(ctx, c, stmt->if_statement.else_branch); }
            wn_byte(c, 0x0B); ctx->block_depth--;
            break;
        case STATEMENT_WHILE:
            wn_byte(c, 0x02); wn_byte(c, WN_VOID); ctx->block_depth++;
            wn_byte(c, 0x03); wn_byte(c, WN_VOID); ctx->block_depth++;
            emit_cond(ctx, c, stmt->while_statement.condition);
            wn_byte(c, 0x45); wn_byte(c, 0x0D); wn_u32(c, 1);
            ctx->loops[ctx->loop_depth++] = (WnLoop){ctx->block_depth - 1, ctx->block_depth};
            wn_emit_stmt(ctx, c, stmt->while_statement.body); ctx->loop_depth--;
            wn_byte(c, 0x0C); wn_u32(c, 0);
            wn_byte(c, 0x0B); ctx->block_depth--; wn_byte(c, 0x0B); ctx->block_depth--;
            break;
        case STATEMENT_DO:
            wn_byte(c, 0x02); wn_byte(c, WN_VOID); ctx->block_depth++;
            wn_byte(c, 0x03); wn_byte(c, WN_VOID); ctx->block_depth++;
            ctx->loops[ctx->loop_depth++] = (WnLoop){ctx->block_depth - 1, ctx->block_depth};
            wn_emit_stmt(ctx, c, stmt->while_statement.body); ctx->loop_depth--;
            emit_cond(ctx, c, stmt->while_statement.condition);
            wn_byte(c, 0x0D); wn_u32(c, 0);
            wn_byte(c, 0x0B); ctx->block_depth--; wn_byte(c, 0x0B); ctx->block_depth--;
            break;
        case STATEMENT_FOR:
            if (stmt->for_statement.initial != NULL) { wn_emit_stmt(ctx, c, stmt->for_statement.initial); }
            wn_byte(c, 0x02); wn_byte(c, WN_VOID); ctx->block_depth++;
            wn_byte(c, 0x03); wn_byte(c, WN_VOID); ctx->block_depth++;
            if (stmt->for_statement.condition != NULL) {
                emit_cond(ctx, c, stmt->for_statement.condition);
                wn_byte(c, 0x45); wn_byte(c, 0x0D); wn_u32(c, 1);
            }
            wn_byte(c, 0x02); wn_byte(c, WN_VOID); ctx->block_depth++;
            ctx->loops[ctx->loop_depth++] = (WnLoop){ctx->block_depth - 2, ctx->block_depth};
            wn_emit_stmt(ctx, c, stmt->for_statement.body); ctx->loop_depth--;
            wn_byte(c, 0x0B); ctx->block_depth--;
            if (stmt->for_statement.step != NULL) { wn_emit_stmt(ctx, c, stmt->for_statement.step); }
            wn_byte(c, 0x0C); wn_u32(c, 0);
            wn_byte(c, 0x0B); ctx->block_depth--; wn_byte(c, 0x0B); ctx->block_depth--;
            break;
        case STATEMENT_SWITCH: wn_emit_switch(ctx, c, stmt); break;
        case STATEMENT_DEFER: if (ctx->defer_count < 64) { ctx->defers[ctx->defer_count++] = stmt->defer_body; } break;
        case STATEMENT_MULTI_BIND: if (stmt->multi_bind.call != NULL) { wn_emit_expr(ctx, c, stmt->multi_bind.call); } break;
        case STATEMENT_GO: if (stmt->go_statement.call != NULL) { wn_emit_expr(ctx, c, stmt->go_statement.call); } break;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) { wn_byte(c, 0x0C); wn_u32(c, (uint32_t)(ctx->block_depth - ctx->loops[ctx->loop_depth - 1].break_depth)); }
            break;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_depth >= 0) { wn_byte(c, 0x0C); wn_u32(c, (uint32_t)(ctx->block_depth - ctx->loops[i].continue_depth)); break; }
            }
            break;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->cur_fn->return_type != TYPE_VOID) {
                if (wn_is_sret(ctx->cur_fn->return_shape)) {
                    if (stmt->return_value->kind == EXPRESSION_CALL) { wn_emit_call_into(ctx, c, stmt->return_value, 0, true); }
                    else {
                        uint32_t sl = wn_alloc_local(ctx, wn_ptr_t(ctx));
                        wn_emit_addr(ctx, c, stmt->return_value); wn_set(c, sl);
                        wn_emit_copy_bytes(ctx, c, ctx->sret_local, sl, shape_size(ctx->cur_fn->return_shape));
                    }
                    wn_emit_defers(ctx, c); wn_emit_epilogue(ctx, c); wn_byte(c, 0x0F);
                } else if (wn_is_slice(ctx->cur_fn->return_shape)) {
                    uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
                    uint32_t ll = wn_alloc_local(ctx, WN_I64);
                    wn_emit_slice(ctx, c, stmt->return_value); wn_set(c, ll); wn_set(c, pl);
                    wn_emit_defers(ctx, c); wn_emit_epilogue(ctx, c);
                    wn_get(c, pl); wn_get(c, ll); wn_byte(c, 0x0F);
                } else {
                    uint32_t rl = wn_alloc_local(ctx, wn_val_t(ctx, ctx->cur_fn->return_type));
                    wn_emit_expr(ctx, c, stmt->return_value);
                    wn_emit_cast(ctx, c, stmt->return_value->type, ctx->cur_fn->return_type);
                    wn_set(c, rl);
                    wn_emit_defers(ctx, c); wn_emit_epilogue(ctx, c);
                    wn_get(c, rl); wn_byte(c, 0x0F);
                }
            } else { wn_emit_defers(ctx, c); wn_emit_epilogue(ctx, c); wn_byte(c, 0x0F); }
            break;
        case STATEMENT_ASM: break;
    }
    ctx->sret_cursor = saved_sret;
}
