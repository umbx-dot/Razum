#include "codegen/wasm/wasm.h"

#include <stdlib.h>

void wasm_emit_start_body(const Function *main_fn, uint32_t main_idx, TextBuffer *code_sec) {
    TextBuffer s = {0};
    uint8_t locals[6] = {WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32, WASM_I32};
    int nlocals = 0;
    if (main_fn->parameters.count == 1 && wasm_is_slice_shape(LIST_AT(main_fn->parameters, Parameter, 0)->shape)) {
        nlocals = 6;
        wasm_byte(&s, 0x41); wasm_s32(&s, 0);
        wasm_byte(&s, 0x41); wasm_s32(&s, 4);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_ARGS_SIZES_GET);
        wasm_byte(&s, 0x1A);
        wasm_byte(&s, 0x41); wasm_s32(&s, 0);
        wasm_byte(&s, 0x28); wasm_u32(&s, 2); wasm_u32(&s, 0);
        wasm_byte(&s, 0x21); wasm_u32(&s, 1);
        wasm_byte(&s, 0x41); wasm_s32(&s, 4);
        wasm_byte(&s, 0x28); wasm_u32(&s, 2); wasm_u32(&s, 0);
        wasm_byte(&s, 0x21); wasm_u32(&s, 2);
        wasm_byte(&s, 0x20); wasm_u32(&s, 1);
        wasm_byte(&s, 0x41); wasm_s32(&s, 4);
        wasm_byte(&s, 0x6C);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_ALLOC);
        wasm_byte(&s, 0x21); wasm_u32(&s, 3);
        wasm_byte(&s, 0x20); wasm_u32(&s, 2);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_ALLOC);
        wasm_byte(&s, 0x21); wasm_u32(&s, 4);
        wasm_byte(&s, 0x20); wasm_u32(&s, 3);
        wasm_byte(&s, 0x20); wasm_u32(&s, 4);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_ARGS_GET);
        wasm_byte(&s, 0x1A);
        wasm_byte(&s, 0x20); wasm_u32(&s, 1);
        wasm_byte(&s, 0x41); wasm_s32(&s, 8);
        wasm_byte(&s, 0x6C);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_ALLOC);
        wasm_byte(&s, 0x21); wasm_u32(&s, 4);
        wasm_byte(&s, 0x41); wasm_s32(&s, 0);
        wasm_byte(&s, 0x21); wasm_u32(&s, 5);
        wasm_byte(&s, 0x02); wasm_byte(&s, WASM_VOID);
        wasm_byte(&s, 0x03); wasm_byte(&s, WASM_VOID);
        wasm_byte(&s, 0x20); wasm_u32(&s, 5);
        wasm_byte(&s, 0x20); wasm_u32(&s, 1);
        wasm_byte(&s, 0x4E);
        wasm_byte(&s, 0x0D); wasm_u32(&s, 1);
        wasm_byte(&s, 0x20); wasm_u32(&s, 4);
        wasm_byte(&s, 0x20); wasm_u32(&s, 5);
        wasm_byte(&s, 0x41); wasm_s32(&s, 8);
        wasm_byte(&s, 0x6C);
        wasm_byte(&s, 0x6A);
        wasm_byte(&s, 0x20); wasm_u32(&s, 3);
        wasm_byte(&s, 0x20); wasm_u32(&s, 5);
        wasm_byte(&s, 0x41); wasm_s32(&s, 4);
        wasm_byte(&s, 0x6C);
        wasm_byte(&s, 0x6A);
        wasm_byte(&s, 0x28); wasm_u32(&s, 2); wasm_u32(&s, 0);
        wasm_byte(&s, 0x36); wasm_u32(&s, 2); wasm_u32(&s, 0);
        wasm_byte(&s, 0x20); wasm_u32(&s, 5);
        wasm_byte(&s, 0x41); wasm_s32(&s, 1);
        wasm_byte(&s, 0x6A);
        wasm_byte(&s, 0x21); wasm_u32(&s, 5);
        wasm_byte(&s, 0x0C); wasm_u32(&s, 0);
        wasm_byte(&s, 0x0B);
        wasm_byte(&s, 0x0B);
        wasm_byte(&s, 0x20); wasm_u32(&s, 4);
        wasm_byte(&s, 0x20); wasm_u32(&s, 1);
    } else {
        for (int p = 0; p < main_fn->parameters.count; p++) {
            const Parameter *param = LIST_AT(main_fn->parameters, Parameter, p);
            if (wasm_is_slice_shape(param->shape)) {
                wasm_byte(&s, 0x41); wasm_s32(&s, 0);
                wasm_byte(&s, 0x41); wasm_s32(&s, 0);
            } else {
                wasm_byte(&s, 0x41); wasm_s32(&s, 0);
            }
        }
    }
    wasm_byte(&s, 0x10);
    wasm_u32(&s, main_idx);
    if (main_fn->return_type != TYPE_VOID) {
        if (nlocals == 0) {
            nlocals = 1;
        }
        wasm_emit_cast(&s, main_fn->return_type, TYPE_INT);
        wasm_byte(&s, 0x22); wasm_u32(&s, 0);
        wasm_byte(&s, 0x04); wasm_byte(&s, WASM_VOID);
        wasm_byte(&s, 0x20); wasm_u32(&s, 0);
        wasm_byte(&s, 0x10); wasm_u32(&s, WASM_FN_PROC_EXIT);
        wasm_byte(&s, 0x0B);
    }
    wasm_emit_func_body(code_sec, nlocals > 0 ? locals : NULL, nlocals, &s);
    free(s.data);
}
