#include "codegen/wasm/wasm.h"

void wasm_emit_stmt(WasmContext *ctx, TextBuffer *code, const Statement *stmt) {
    if (stmt == NULL) {
        return;
    }
    switch (stmt->kind) {
        case STATEMENT_BLOCK:
            for (int i = 0; i < stmt->block.count; i++) {
                wasm_emit_stmt(ctx, code, LIST_AT(stmt->block, Statement, i));
            }
            return;
        case STATEMENT_DECLARATION: {
            const Symbol *sym = stmt->declaration.symbol;
            WasmVar *v = wasm_find_var(ctx, sym);
            if (v == NULL) {
                return;
            }
            if (v->on_stack) {
                if (is_aggregate(sym->type)) {
                    wasm_emit_init_aggregate(ctx, code, ctx->frame_base_local, v->stack_offset, sym->shape,
                                             stmt->declaration.initial);
                } else {
                    wasm_byte(code, 0x20);
                    wasm_u32(code, ctx->frame_base_local);
                    if (stmt->declaration.initial != NULL) {
                        wasm_emit_expr(ctx, code, stmt->declaration.initial);
                        wasm_emit_cast(code, stmt->declaration.initial->type, sym->type);
                    } else {
                        uint8_t wt = wasm_val_type(sym->type);
                        if (wt == WASM_I64) { wasm_byte(code, 0x42); wasm_s64(code, 0); }
                        else if (wt == WASM_F32) { wasm_byte(code, 0x43); wasm_f32(code, 0.0f); }
                        else if (wt == WASM_F64) { wasm_byte(code, 0x44); wasm_f64(code, 0.0); }
                        else { wasm_byte(code, 0x41); wasm_s32(code, 0); }
                    }
                    wasm_emit_store(code, sym->type, (uint32_t)v->stack_offset);
                }
                return;
            }
            if (stmt->declaration.initial != NULL) {
                wasm_emit_expr(ctx, code, stmt->declaration.initial);
                wasm_emit_cast(code, stmt->declaration.initial->type, sym->type);
                wasm_byte(code, 0x21);
                wasm_u32(code, v->local_index);
            }
            return;
        }
        case STATEMENT_ASSIGNMENT:
            wasm_emit_assign(ctx, code, stmt->assignment.target, stmt->assignment.operator, stmt->assignment.value);
            return;
        case STATEMENT_INCREMENT:
            wasm_emit_inc_dec(ctx, code, stmt->increment.target, stmt->increment.is_increment);
            return;
        case STATEMENT_CALL:
            wasm_emit_expr(ctx, code, stmt->call);
            if (stmt->call->type != TYPE_VOID) {
                wasm_byte(code, 0x1A);
            }
            return;
        case STATEMENT_IF:
            wasm_emit_expr(ctx, code, stmt->if_statement.condition);
            wasm_byte(code, 0x04);
            wasm_byte(code, WASM_VOID);
            ctx->block_depth++;
            wasm_emit_stmt(ctx, code, stmt->if_statement.then_branch);
            if (stmt->if_statement.else_branch != NULL) {
                wasm_byte(code, 0x05);
                wasm_emit_stmt(ctx, code, stmt->if_statement.else_branch);
            }
            wasm_byte(code, 0x0B);
            ctx->block_depth--;
            return;
        case STATEMENT_WHILE:
            wasm_emit_while(ctx, code, stmt);
            return;
        case STATEMENT_DO:
            wasm_emit_do(ctx, code, stmt);
            return;
        case STATEMENT_FOR:
            wasm_emit_for(ctx, code, stmt);
            return;
        case STATEMENT_SWITCH:
            wasm_emit_switch(ctx, code, stmt);
            return;
        case STATEMENT_BREAK:
            if (ctx->loop_depth > 0) {
                wasm_byte(code, 0x0C);
                wasm_u32(code, (uint32_t)(ctx->block_depth - ctx->loops[ctx->loop_depth - 1].break_depth));
            }
            return;
        case STATEMENT_CONTINUE:
            for (int i = ctx->loop_depth - 1; i >= 0; i--) {
                if (ctx->loops[i].continue_depth >= 0) {
                    wasm_byte(code, 0x0C);
                    wasm_u32(code, (uint32_t)(ctx->block_depth - ctx->loops[i].continue_depth));
                    return;
                }
            }
            return;
        case STATEMENT_RETURN:
            if (stmt->return_value != NULL && ctx->current_function->return_type != TYPE_VOID) {
                uint8_t rt = wasm_val_type(ctx->current_function->return_type);
                uint32_t tmp = wasm_alloc_local(ctx, rt);
                wasm_emit_expr(ctx, code, stmt->return_value);
                wasm_emit_cast(code, stmt->return_value->type, ctx->current_function->return_type);
                wasm_byte(code, 0x21);
                wasm_u32(code, tmp);
                wasm_emit_epilogue(ctx, code);
                wasm_byte(code, 0x20);
                wasm_u32(code, tmp);
            } else {
                wasm_emit_epilogue(ctx, code);
            }
            wasm_byte(code, 0x0F);
            return;
        default:
            return;
    }
}
