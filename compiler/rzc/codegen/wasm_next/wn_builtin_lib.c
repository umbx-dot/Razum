#include "codegen/wasm_next/wn_internal.h"

#include <string.h>

static bool emit_text_lib(WnCtx *ctx, TextBuffer *c, const char *n, const Expression *expr) {
    int argc = expr->call.arguments.count;
    if (strcmp(n, "length") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_STRLEN); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); return true;
    }
    if ((strcmp(n, "compare") == 0 || strcmp(n, "find_char") == 0) && argc == 2) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        if (strcmp(n, "compare") == 0) { wn_call_rt(ctx, c, WN_RT_STRCMP); wn_emit_cast(ctx, c, TYPE_INT, expr->type); }
        else { wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_INT); wn_call_rt(ctx, c, WN_RT_FIND_CHAR); wn_emit_cast(ctx, c, TYPE_LONG, expr->type); }
        return true;
    }
    if ((strcmp(n, "copy") == 0 || strcmp(n, "concat") == 0 || strcmp(n, "text_find_byte") == 0 ||
         strcmp(n, "int_to_text") == 0 || strcmp(n, "ulong_to_text") == 0 || strcmp(n, "double_to_text") == 0) && argc == 2) {
        wn_emit_slice(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        const Expression *a1 = LIST_AT(expr->call.arguments, Expression, 1);
        wn_emit_expr(ctx, c, a1);
        uint32_t rt = WN_RT_TEXT_COPY;
        if (strcmp(n, "concat") == 0) { rt = WN_RT_TEXT_CONCAT; }
        else if (strcmp(n, "text_find_byte") == 0) { wn_emit_cast(ctx, c, a1->type, TYPE_INT); rt = WN_RT_FIND_BYTE; }
        else if (strcmp(n, "int_to_text") == 0) { wn_emit_cast(ctx, c, a1->type, TYPE_LONG); rt = WN_RT_INT_TO_TEXT; }
        else if (strcmp(n, "ulong_to_text") == 0) { wn_emit_cast(ctx, c, a1->type, TYPE_ULONG); rt = WN_RT_ULONG_TO_TEXT; }
        else if (strcmp(n, "double_to_text") == 0) { wn_emit_cast(ctx, c, a1->type, TYPE_DOUBLE); rt = WN_RT_DOUBLE_TO_TEXT; }
        wn_call_rt(ctx, c, rt);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return true;
    }
    if ((strcmp(n, "http_copy") == 0 || strcmp(n, "file_copy_bytes") == 0) && argc == 3) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 2));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 2)->type, TYPE_LONG);
        wn_call_rt(ctx, c, WN_RT_MEMCPY);
        return true;
    }
    if (strcmp(n, "http_find") == 0 && argc == 3) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_LONG);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 2));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 2)->type, TYPE_INT);
        wn_call_rt(ctx, c, WN_RT_FIND_BYTE);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(n, "json_ascii_end") == 0 && argc == 3) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_INT);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 2));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 2)->type, TYPE_INT);
        wn_call_rt(ctx, c, WN_RT_JSON_ASCII_END);
        wn_emit_cast(ctx, c, TYPE_INT, expr->type);
        return true;
    }
    if (strcmp(n, "parse_int") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_PARSE_INT);
        wn_emit_cast(ctx, c, TYPE_LONG, expr->type);
        return true;
    }
    if (strcmp(n, "parse_double") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_PARSE_DOUBLE);
        return true;
    }
    return false;
}

static bool emit_atomic_lib(WnCtx *ctx, TextBuffer *c, const char *n, const Expression *expr) {
    int argc = expr->call.arguments.count;
    if ((strcmp(n, "atomic_load") == 0 || strcmp(n, "futex_load") == 0) && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_load(ctx, c, strcmp(n, "futex_load") == 0 ? TYPE_INT : TYPE_LONG, 0);
        return true;
    }
    if (strcmp(n, "atomic_store") == 0 && argc == 2) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_LONG);
        wn_emit_store(ctx, c, TYPE_LONG, 0);
        return true;
    }
    if (strcmp(n, "atomic_add") == 0 && argc == 2) {
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t ol = wn_alloc_local(ctx, WN_I64);
        uint32_t dl = wn_alloc_local(ctx, WN_I64);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)); wn_tee(c, pl);
        wn_emit_load(ctx, c, TYPE_LONG, 0); wn_set(c, ol);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, TYPE_LONG); wn_set(c, dl);
        wn_get(c, pl); wn_get(c, ol); wn_get(c, dl); wn_byte(c, 0x7C);
        wn_emit_store(ctx, c, TYPE_LONG, 0);
        wn_get(c, ol);
        return true;
    }
    if ((strcmp(n, "atomic_exchange") == 0 || strcmp(n, "futex_exchange") == 0) && argc == 2) {
        bool w = strcmp(n, "futex_exchange") == 0;
        ValueType vt = w ? TYPE_INT : TYPE_LONG;
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t ol = wn_alloc_local(ctx, w ? WN_I32 : WN_I64);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)); wn_tee(c, pl);
        wn_emit_load(ctx, c, vt, 0); wn_set(c, ol);
        wn_get(c, pl);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, vt);
        wn_emit_store(ctx, c, vt, 0);
        wn_get(c, ol);
        return true;
    }
    if ((strcmp(n, "atomic_compare_exchange") == 0 || strcmp(n, "futex_compare_exchange") == 0) && argc == 3) {
        bool w = strcmp(n, "futex_compare_exchange") == 0;
        ValueType vt = w ? TYPE_INT : TYPE_LONG;
        uint32_t pl = wn_alloc_local(ctx, wn_ptr_t(ctx));
        uint32_t el = wn_alloc_local(ctx, w ? WN_I32 : WN_I64);
        uint32_t dl = wn_alloc_local(ctx, w ? WN_I32 : WN_I64);
        uint32_t ol = wn_alloc_local(ctx, w ? WN_I32 : WN_I64);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)); wn_set(c, pl);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 1));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 1)->type, vt); wn_set(c, el);
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 2));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 2)->type, vt); wn_set(c, dl);
        wn_get(c, pl); wn_emit_load(ctx, c, vt, 0); wn_tee(c, ol);
        wn_get(c, el); wn_byte(c, w ? 0x46 : 0x51);
        wn_byte(c, 0x04); wn_byte(c, WN_I32);
        wn_get(c, pl); wn_get(c, dl); wn_emit_store(ctx, c, vt, 0);
        if (w) { wn_get(c, ol); } else { wn_i32_const(c, 1); }
        wn_byte(c, 0x05);
        if (w) { wn_get(c, ol); } else { wn_i32_const(c, 0); }
        wn_byte(c, 0x0B);
        return true;
    }
    if (strcmp(n, "atomic_pause") == 0 || strcmp(n, "futex_end_wait") == 0) { return true; }
    if (strcmp(n, "futex_begin_wait") == 0 || strcmp(n, "futex_advance_if_waiting") == 0 ||
        strcmp(n, "thread_clone") == 0 || strcmp(n, "__rz_go_spawn") == 0 || strcmp(n, "__rz_coro_spawn") == 0) {
        wn_zero_const(c, wn_val_t(ctx, expr->type));
        return true;
    }
    return false;
}

static bool emit_stdio_lib(WnCtx *ctx, TextBuffer *c, const char *n, const Expression *expr) {
    int argc = expr->call.arguments.count;
    if (strcmp(n, "flush_output") == 0) { return true; }
    if (strcmp(n, "print_line") == 0) { wn_emit_write_lit(ctx, c, 1, "\n", 1); return true; }
    if ((strcmp(n, "print_string") == 0 || strcmp(n, "write_string") == 0 ||
         strcmp(n, "write_formatted_text") == 0 || strcmp(n, "write_error") == 0 ||
         strcmp(n, "print_char") == 0 || strcmp(n, "write_char") == 0 ||
         strcmp(n, "print_chars") == 0 || strcmp(n, "write_chars") == 0 ||
         strcmp(n, "print_long") == 0 || strcmp(n, "write_long") == 0 ||
         strcmp(n, "print_ulong") == 0 || strcmp(n, "write_ulong") == 0 ||
         strcmp(n, "print_double") == 0 || strcmp(n, "write_double") == 0 ||
         strcmp(n, "print_float") == 0 || strcmp(n, "write_float") == 0) && argc == 1) {
        uint32_t fd = strcmp(n, "write_error") == 0 ? 2 : 1;
        wn_emit_print_val(ctx, c, LIST_AT(expr->call.arguments, Expression, 0), fd);
        if (strncmp(n, "print_", 6) == 0) { wn_emit_write_lit(ctx, c, 1, "\n", 1); }
        return true;
    }
    if (strcmp(n, "read_input_byte") == 0 && argc == 1) {
        wn_emit_expr(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_emit_cast(ctx, c, LIST_AT(expr->call.arguments, Expression, 0)->type, TYPE_INT);
        wn_call_rt(ctx, c, WN_RT_READ_BYTE); return true;
    }
    if (strcmp(n, "read_input") == 0 && argc == 1) {
        wn_emit_slice(ctx, c, LIST_AT(expr->call.arguments, Expression, 0));
        wn_call_rt(ctx, c, WN_RT_READ_INPUT); return true;
    }
    if (strcmp(n, "read_int") == 0 || strcmp(n, "read_long") == 0) { wn_call_rt(ctx, c, WN_RT_READ_INT); return true; }
    if (strcmp(n, "read_double") == 0) { wn_call_rt(ctx, c, WN_RT_READ_DOUBLE); return true; }
    return false;
}

bool wn_emit_builtin_lib(WnCtx *ctx, TextBuffer *c, const Expression *expr) {
    const char *n = expr->call.name;
    if (n == NULL) { return false; }
    if (strcmp(n, "aes_cpu_features") == 0 || strcmp(n, "sha256_cpu_features") == 0 ||
        strcmp(n, "http_signal_action") == 0 || strcmp(n, "http_https_image") == 0 ||
        strcmp(n, "archive_image") == 0) {
        if (expr->type != TYPE_VOID) { wn_zero_const(c, wn_val_t(ctx, expr->type)); }
        return true;
    }
    if (strcmp(n, "aes_encrypt_hardware") == 0 || strcmp(n, "gcm_multiply_hardware") == 0 ||
        strcmp(n, "gcm_ctr_hardware") == 0 || strcmp(n, "gcm_ghash_hardware") == 0 ||
        strcmp(n, "gcm_table_hardware") == 0 || strcmp(n, "gcm_seal_hardware") == 0 ||
        strcmp(n, "gcm_seal_vaes_hardware") == 0 || strcmp(n, "sha256_blocks_hardware") == 0 ||
        strcmp(n, "gui_fill_pixels") == 0 || strcmp(n, "gui_wl_copy_pixels") == 0) {
        return true;
    }
    return emit_text_lib(ctx, c, n, expr) || emit_atomic_lib(ctx, c, n, expr) || emit_stdio_lib(ctx, c, n, expr);
}
