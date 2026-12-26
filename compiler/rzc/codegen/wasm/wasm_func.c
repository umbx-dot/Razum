#include "codegen/wasm/wasm.h"

#include <stdlib.h>
#include <string.h>

bool wasm_skip_builtin(const Function *fn) {
    return strcmp(fn->name, "os__Exit") == 0 || strcmp(fn->name, "__rz_panic") == 0 ||
           strcmp(fn->name, "os__Getpid") == 0 || strcmp(fn->name, "os__Getenv") == 0 ||
           strcmp(fn->name, "os__ReadFile") == 0 || strcmp(fn->name, "os__WriteFile") == 0 ||
           strcmp(fn->name, "os__AppendFile") == 0 || strcmp(fn->name, "os__Exists") == 0 ||
           strcmp(fn->name, "os__IsDir") == 0 || strcmp(fn->name, "os__IsFile") == 0 ||
           strcmp(fn->name, "os__FileSize") == 0 || strcmp(fn->name, "os__Mkdir") == 0 ||
           strcmp(fn->name, "os__MkdirAll") == 0 || strcmp(fn->name, "os__Remove") == 0 ||
           strcmp(fn->name, "os__RemoveDir") == 0 || strcmp(fn->name, "os__Rename") == 0 ||
           strcmp(fn->name, "time__NowMonotonicNs") == 0 || strcmp(fn->name, "time_monotonic_ns") == 0 ||
           strcmp(fn->name, "time__NowUnixMs") == 0 || strcmp(fn->name, "time__Sleep") == 0 ||
           strcmp(fn->name, "length") == 0 || strcmp(fn->name, "sqrt") == 0 ||
           strcmp(fn->name, "fmt__Println") == 0 || strcmp(fn->name, "fmt__Print") == 0;
}

void wasm_emit_user_function(WasmContext *ctx, const Function *fn, TextBuffer *code_sec) {
    ctx->current_function = fn;
    ctx->var_count = 0;
    ctx->local_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->block_depth = 0;

    int pslot = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        if (wasm_is_slice_shape(p->shape)) {
            wasm_add_var(ctx, (WasmVar){p->symbol, (uint32_t)pslot, (uint32_t)(pslot + 1), 0, WASM_I32, false, true});
            pslot += 2;
        } else {
            wasm_add_var(ctx, (WasmVar){p->symbol, (uint32_t)pslot, 0, 0, wasm_val_type(p->type), false, false});
            pslot++;
        }
    }
    ctx->param_slot_count = pslot;

    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        bool need_stack = sym->address_taken || is_aggregate(sym->type);
        if (need_stack) {
            int align = shape_alignment(sym->shape);
            if (align < 4) {
                align = 4;
            }
            ctx->frame_size = (ctx->frame_size + align - 1) & ~(align - 1);
            int32_t off = ctx->frame_size;
            ctx->frame_size += shape_size(sym->shape);
            wasm_add_var(ctx, (WasmVar){sym, 0, 0, off, wasm_val_type(sym->type), true, wasm_is_slice_shape(sym->shape)});
        } else {
            uint8_t wt = wasm_val_type(sym->type);
            uint32_t idx = wasm_alloc_local(ctx, wt);
            wasm_add_var(ctx, (WasmVar){sym, idx, 0, 0, wt, false, false});
        }
    }

    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        if (p->symbol->address_taken) {
            WasmVar *v = wasm_find_var(ctx, p->symbol);
            ctx->frame_size = (ctx->frame_size + 7) & ~7;
            v->stack_offset = ctx->frame_size;
            ctx->frame_size += shape_size(p->shape);
            v->on_stack = true;
        }
    }

    ctx->frame_size = (ctx->frame_size + 15) & ~15;
    TextBuffer instrs = {0};
    if (ctx->frame_size > 0) {
        ctx->frame_base_local = wasm_alloc_local(ctx, WASM_I32);
        wasm_byte(&instrs, 0x23); wasm_u32(&instrs, WASM_GLOBAL_SP);
        wasm_byte(&instrs, 0x41); wasm_s32(&instrs, ctx->frame_size);
        wasm_byte(&instrs, 0x6B);
        wasm_byte(&instrs, 0x22); wasm_u32(&instrs, ctx->frame_base_local);
        wasm_byte(&instrs, 0x24); wasm_u32(&instrs, WASM_GLOBAL_SP);
        for (int i = 0; i < fn->parameters.count; i++) {
            const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
            if (p->symbol->address_taken) {
                WasmVar *v = wasm_find_var(ctx, p->symbol);
                wasm_byte(&instrs, 0x20); wasm_u32(&instrs, ctx->frame_base_local);
                wasm_byte(&instrs, 0x20); wasm_u32(&instrs, v->local_index);
                wasm_emit_store(&instrs, p->type, (uint32_t)v->stack_offset);
            }
        }
    }

    wasm_emit_stmt(ctx, &instrs, fn->body);
    wasm_emit_epilogue(ctx, &instrs);
    if (fn->return_type != TYPE_VOID) {
        uint8_t rt = wasm_val_type(fn->return_type);
        if (rt == WASM_I64) { wasm_byte(&instrs, 0x42); wasm_s64(&instrs, 0); }
        else if (rt == WASM_F32) { wasm_byte(&instrs, 0x43); wasm_f32(&instrs, 0.0f); }
        else if (rt == WASM_F64) { wasm_byte(&instrs, 0x44); wasm_f64(&instrs, 0.0); }
        else { wasm_byte(&instrs, 0x41); wasm_s32(&instrs, 0); }
    }
    wasm_emit_func_body(code_sec, ctx->local_types, ctx->local_count, &instrs);
    free(instrs.data);
}
