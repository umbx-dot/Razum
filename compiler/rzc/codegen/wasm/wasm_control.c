#include "codegen/wasm/wasm.h"

void wasm_emit_while(WasmContext *ctx, TextBuffer *code, const Statement *stmt) {
    wasm_byte(code, 0x02);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int break_d = ctx->block_depth;
    wasm_byte(code, 0x03);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int cont_d = ctx->block_depth;
    wasm_emit_expr(ctx, code, stmt->while_statement.condition);
    wasm_byte(code, 0x45);
    wasm_byte(code, 0x0D);
    wasm_u32(code, 1);
    ctx->loops[ctx->loop_depth++] = (WasmLoop){break_d, cont_d};
    wasm_emit_stmt(ctx, code, stmt->while_statement.body);
    ctx->loop_depth--;
    wasm_byte(code, 0x0C);
    wasm_u32(code, 0);
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
}

void wasm_emit_do(WasmContext *ctx, TextBuffer *code, const Statement *stmt) {
    wasm_byte(code, 0x02);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int break_d = ctx->block_depth;
    wasm_byte(code, 0x03);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int cont_d = ctx->block_depth;
    ctx->loops[ctx->loop_depth++] = (WasmLoop){break_d, cont_d};
    wasm_emit_stmt(ctx, code, stmt->while_statement.body);
    ctx->loop_depth--;
    wasm_emit_expr(ctx, code, stmt->while_statement.condition);
    wasm_byte(code, 0x0D);
    wasm_u32(code, 0);
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
}

void wasm_emit_for(WasmContext *ctx, TextBuffer *code, const Statement *stmt) {
    if (stmt->for_statement.initial != NULL) {
        wasm_emit_stmt(ctx, code, stmt->for_statement.initial);
    }
    wasm_byte(code, 0x02);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int break_d = ctx->block_depth;
    wasm_byte(code, 0x03);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    if (stmt->for_statement.condition != NULL) {
        wasm_emit_expr(ctx, code, stmt->for_statement.condition);
        wasm_byte(code, 0x45);
        wasm_byte(code, 0x0D);
        wasm_u32(code, 1);
    }
    wasm_byte(code, 0x02);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int cont_d = ctx->block_depth;
    ctx->loops[ctx->loop_depth++] = (WasmLoop){break_d, cont_d};
    wasm_emit_stmt(ctx, code, stmt->for_statement.body);
    ctx->loop_depth--;
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
    if (stmt->for_statement.step != NULL) {
        wasm_emit_stmt(ctx, code, stmt->for_statement.step);
    }
    wasm_byte(code, 0x0C);
    wasm_u32(code, 0);
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
}

void wasm_emit_switch(WasmContext *ctx, TextBuffer *code, const Statement *stmt) {
    uint8_t vt = wasm_val_type(stmt->switch_statement.value->type);
    uint32_t val_local = wasm_alloc_local(ctx, vt);
    wasm_emit_expr(ctx, code, stmt->switch_statement.value);
    wasm_byte(code, 0x21);
    wasm_u32(code, val_local);
    wasm_byte(code, 0x02);
    wasm_byte(code, WASM_VOID);
    ctx->block_depth++;
    int break_d = ctx->block_depth;
    ctx->loops[ctx->loop_depth++] = (WasmLoop){break_d, -1};
    const SwitchCase *def_case = NULL;
    for (int i = 0; i < stmt->switch_statement.cases.count; i++) {
        const SwitchCase *sc = LIST_AT(stmt->switch_statement.cases, SwitchCase, i);
        if (sc->is_default) {
            def_case = sc;
            continue;
        }
        for (int v = 0; v < sc->values.count; v++) {
            wasm_byte(code, 0x20);
            wasm_u32(code, val_local);
            const Expression *ce = LIST_AT(sc->values, Expression, v);
            wasm_emit_expr(ctx, code, ce);
            wasm_emit_cast(code, ce->type, stmt->switch_statement.value->type);
            wasm_byte(code, vt == WASM_I64 ? 0x51 : 0x46);
            if (v > 0) {
                wasm_byte(code, 0x72);
            }
        }
        wasm_byte(code, 0x04);
        wasm_byte(code, WASM_VOID);
        ctx->block_depth++;
        wasm_emit_stmt(ctx, code, sc->body);
        wasm_byte(code, 0x0C);
        wasm_u32(code, (uint32_t)(ctx->block_depth - break_d));
        wasm_byte(code, 0x0B);
        ctx->block_depth--;
    }
    if (def_case != NULL) {
        wasm_emit_stmt(ctx, code, def_case->body);
    }
    ctx->loop_depth--;
    wasm_byte(code, 0x0B);
    ctx->block_depth--;
}
