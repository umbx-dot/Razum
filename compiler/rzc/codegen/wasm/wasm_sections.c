#include "codegen/wasm/wasm.h"

static void emit_sig(TextBuffer *sec, uint32_t np, const uint8_t *params, uint32_t nr, const uint8_t *rets) {
    wasm_byte(sec, 0x60);
    wasm_u32(sec, np);
    for (uint32_t i = 0; i < np; i++) {
        wasm_byte(sec, params[i]);
    }
    wasm_u32(sec, nr);
    for (uint32_t i = 0; i < nr; i++) {
        wasm_byte(sec, rets[i]);
    }
}

static void emit_import(TextBuffer *sec, const char *name, uint32_t type_idx) {
    wasm_str(sec, "wasi_snapshot_preview1");
    wasm_str(sec, name);
    wasm_byte(sec, 0x00);
    wasm_u32(sec, type_idx);
}

void wasm_emit_type_section(WasmContext *ctx, bool has_main, TextBuffer *type_sec) {
    static const uint8_t I = WASM_I32;
    static const uint8_t L = WASM_I64;
    static const uint8_t D = WASM_F64;
    static const uint8_t P4I[] = {I, I, I, I};
    static const uint8_t P1I[] = {I};
    static const uint8_t P2I[] = {I, I};
    static const uint8_t P3ILI[] = {I, L, I};
    static const uint8_t P9[] = {I, I, I, I, I, L, L, I, I};
    static const uint8_t P3I[] = {I, I, I};
    static const uint8_t P6I[] = {I, I, I, I, I, I};
    static const uint8_t P5I[] = {I, I, I, I, I};
    static const uint8_t P2IL[] = {I, L};
    static const uint8_t P2ID[] = {I, D};
    static const uint8_t RI[] = {I};
    static const uint8_t RL[] = {L};

    uint32_t total_types = WASM_FN_USER_BASE + (uint32_t)ctx->func_count + (has_main ? 1u : 0u);
    wasm_u32(type_sec, total_types);

    emit_sig(type_sec, 4, P4I, 1, RI);
    emit_sig(type_sec, 1, P1I, 0, NULL);
    emit_sig(type_sec, 2, P2I, 1, RI);
    emit_sig(type_sec, 2, P2I, 1, RI);
    emit_sig(type_sec, 3, P3ILI, 1, RI);
    emit_sig(type_sec, 4, P4I, 1, RI);
    emit_sig(type_sec, 2, P2I, 1, RI);
    emit_sig(type_sec, 2, P2I, 1, RI);
    emit_sig(type_sec, 9, P9, 1, RI);
    emit_sig(type_sec, 1, P1I, 1, RI);
    emit_sig(type_sec, 3, P3I, 1, RI);
    emit_sig(type_sec, 3, P3I, 1, RI);
    emit_sig(type_sec, 3, P3I, 1, RI);
    emit_sig(type_sec, 6, P6I, 1, RI);
    emit_sig(type_sec, 5, P5I, 1, RI);
    emit_sig(type_sec, 3, P3I, 0, NULL);
    emit_sig(type_sec, 1, P1I, 1, RI);
    emit_sig(type_sec, 2, P2I, 0, NULL);
    emit_sig(type_sec, 2, P2IL, 0, NULL);
    emit_sig(type_sec, 2, P2IL, 0, NULL);
    emit_sig(type_sec, 2, P2ID, 0, NULL);
    emit_sig(type_sec, 1, P1I, 1, RI);
    emit_sig(type_sec, 1, P1I, 1, RL);
    emit_sig(type_sec, 1, P1I, 1, RI);
    emit_sig(type_sec, 3, P3I, 1, RI);
    emit_sig(type_sec, 1, P1I, 1, RI);
    emit_sig(type_sec, 1, P1I, 1, RI);

    for (int i = 0; i < ctx->func_count; i++) {
        const Function *fn = ctx->funcs[i].function;
        ctx->funcs[i].type_index = (uint32_t)(WASM_FN_USER_BASE + i);
        uint32_t pcount = 0;
        for (int p = 0; p < fn->parameters.count; p++) {
            pcount += wasm_is_slice_shape(LIST_AT(fn->parameters, Parameter, p)->shape) ? 2u : 1u;
        }
        wasm_byte(type_sec, 0x60);
        wasm_u32(type_sec, pcount);
        for (int p = 0; p < fn->parameters.count; p++) {
            const Parameter *param = LIST_AT(fn->parameters, Parameter, p);
            if (wasm_is_slice_shape(param->shape)) {
                wasm_byte(type_sec, WASM_I32);
                wasm_byte(type_sec, WASM_I32);
            } else {
                wasm_byte(type_sec, wasm_val_type(param->type));
            }
        }
        if (fn->return_type == TYPE_VOID) {
            wasm_u32(type_sec, 0);
        } else {
            wasm_u32(type_sec, 1);
            wasm_byte(type_sec, wasm_val_type(fn->return_type));
        }
    }
    if (has_main) {
        emit_sig(type_sec, 0, NULL, 0, NULL);
    }
}

void wasm_emit_import_section(TextBuffer *import_sec) {
    wasm_u32(import_sec, WASM_IMPORT_COUNT);
    emit_import(import_sec, "fd_write", WASM_FN_FD_WRITE);
    emit_import(import_sec, "proc_exit", WASM_FN_PROC_EXIT);
    emit_import(import_sec, "args_sizes_get", WASM_FN_ARGS_SIZES_GET);
    emit_import(import_sec, "args_get", WASM_FN_ARGS_GET);
    emit_import(import_sec, "clock_time_get", WASM_FN_CLOCK_TIME_GET);
    emit_import(import_sec, "fd_read", WASM_FN_FD_READ);
    emit_import(import_sec, "environ_sizes_get", WASM_FN_ENVIRON_SIZES_GET);
    emit_import(import_sec, "environ_get", WASM_FN_ENVIRON_GET);
    emit_import(import_sec, "path_open", WASM_FN_PATH_OPEN);
    emit_import(import_sec, "fd_close", WASM_FN_FD_CLOSE);
    emit_import(import_sec, "path_create_directory", WASM_FN_PATH_MKDIR);
    emit_import(import_sec, "path_unlink_file", WASM_FN_PATH_UNLINK);
    emit_import(import_sec, "path_remove_directory", WASM_FN_PATH_RMDIR);
    emit_import(import_sec, "path_rename", WASM_FN_PATH_RENAME);
    emit_import(import_sec, "path_filestat_get", WASM_FN_PATH_FILESTAT);
}
