#include "checking/checking.h"
#include "codegen/wasm/wasm.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include "driver/driver.h"
#include "format/format.h"
#include "verify/verify.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void wasm_heap_reset(void);
void wasm_diag_clear(void);
const char *wasm_diag_data(void);
size_t wasm_diag_size(void);
void wasm_stdout_clear(void);
const char *wasm_stdout_data(void);
size_t wasm_stdout_size(void);

static Arena wasm_arena = {0};
static const char *out_ptr = NULL;
static size_t out_len = 0;

__attribute__((export_name("rzc_wasm_reset")))
void rzc_wasm_reset(void) {
    wasm_arena.block = NULL;
    arena_select(&wasm_arena);
    wasm_heap_reset();
    wasm_diag_clear();
    wasm_stdout_clear();
    diagnostic_count = 0;
    diagnostic_silent = false;
    diagnostic_recovery = NULL;
    clear_diagnostic_sources();
    import_folders = (PointerList){0};
    out_ptr = NULL;
    out_len = 0;
}

__attribute__((export_name("rzc_wasm_alloc")))
void *rzc_wasm_alloc(size_t size) {
    return malloc(size + 1);
}

__attribute__((export_name("rzc_wasm_compile")))
int rzc_wasm_compile(const char *source, size_t length) {
    out_ptr = NULL;
    out_len = 0;
    LoadedProgram loaded = load_program("main.rz", source, length, TARGET_LINUX, TARGET_CPU_WASM32, false, NULL);
    if (diagnostic_count > 0) {
        return 1;
    }
    check_program(loaded.program, true);
    if (diagnostic_count > 0) {
        return 1;
    }
    TextBuffer wasm = emit_wasm_program(loaded.program);
    if (wasm.data == NULL || wasm.length == 0) {
        return 1;
    }
    out_ptr = wasm.data;
    out_len = wasm.length;
    return 0;
}

__attribute__((export_name("rzc_wasm_verify")))
int rzc_wasm_verify(const char *source, size_t length) {
    out_ptr = NULL;
    out_len = 0;
    wasm_stdout_clear();
    LoadedProgram loaded = load_program("main.rz", source, length, TARGET_LINUX, TARGET_CPU_WASM32, false, NULL);
    if (diagnostic_count > 0) {
        return 2;
    }
    check_program(loaded.program, true);
    if (diagnostic_count > 0) {
        return 2;
    }
    int status = verify_program(loaded.program, false);
    out_ptr = wasm_stdout_data();
    out_len = wasm_stdout_size();
    return status;
}

__attribute__((export_name("rzc_wasm_fmt")))
int rzc_wasm_fmt(const char *source, size_t length) {
    out_ptr = NULL;
    out_len = 0;
    char *formatted = format_razum_source(source, length);
    if (formatted == NULL) {
        return 1;
    }
    out_ptr = formatted;
    out_len = strlen(formatted);
    return 0;
}

__attribute__((export_name("rzc_wasm_output_ptr")))
const char *rzc_wasm_output_ptr(void) {
    return out_ptr;
}

__attribute__((export_name("rzc_wasm_output_len")))
size_t rzc_wasm_output_len(void) {
    return out_len;
}

__attribute__((export_name("rzc_wasm_diag_ptr")))
const char *rzc_wasm_diag_ptr(void) {
    return wasm_diag_data();
}

__attribute__((export_name("rzc_wasm_diag_len")))
size_t rzc_wasm_diag_len(void) {
    return wasm_diag_size();
}
