#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

static bool is_intercepted_name(const char *nm) {
    static const char *const NAMES[] = {
        "os__Exit", "__rz_panic", "os__Getpid", "os__Getenv",
        "os__WriteFile", "os__AppendFile", "os__ReadFile",
        "os__Exists", "os__IsDir", "os__IsFile", "os__FileSize",
        "__rz_go_spawn", "__rz_coro_spawn",
        "system_call", "system_call6", "environment_entries", "linux_read_clock",
        "os_ensure_sig_page", "archive_image", "http_https_image", "http_signal_action",
        "atomic_load", "atomic_store", "atomic_add", "atomic_exchange",
        "atomic_compare_exchange", "atomic_pause",
        "futex_load", "futex_exchange", "futex_compare_exchange",
        "futex_begin_wait", "futex_end_wait", "futex_advance_if_waiting",
        "thread_clone",
        "sqrt", "floor", "ceil", "trunc",
        "length", "compare", "copy", "concat",
        "int_to_text", "ulong_to_text", "double_to_text",
        "parse_int", "parse_double", "find_char", "text_find_byte",
        "http_find", "http_copy", "file_copy_bytes", "json_ascii_end",
        "gui_fill_pixels", "gui_wl_copy_pixels",
        "aes_cpu_features", "sha256_cpu_features",
        "aes_encrypt_hardware", "gcm_multiply_hardware", "gcm_ctr_hardware",
        "gcm_ghash_hardware", "gcm_table_hardware", "gcm_seal_hardware",
        "gcm_seal_vaes_hardware", "sha256_blocks_hardware",
        "flush_output", "print_line", "write_error", "print_error",
        "write_formatted_text", "read_input", "read_int", "read_long",
        "read_double", "read_input_byte",
        "print_char", "print_chars", "print_double", "print_float",
        "print_long", "print_string", "print_ulong",
        "write_char", "write_chars", "write_double", "write_float",
        "write_long", "write_string", "write_ulong",
        NULL
    };
    for (int i = 0; NAMES[i] != NULL; i++) {
        if (strcmp(nm, NAMES[i]) == 0) { return true; }
    }
    return false;
}

bool s390_skip_builtin(const Function *fn) {
    if (fn == NULL || fn->name == NULL) { return false; }
    if (strcmp(fn->name, "__rz_panic") == 0 ||
        strcmp(fn->name, "__rz_go_spawn") == 0 ||
        strcmp(fn->name, "__rz_coro_spawn") == 0) {
        return true;
    }
    return fn->is_library && is_intercepted_name(fn->name);
}

static void save_param_slot(TextBuffer *c, int32_t disp, bool is_fp, int *ireg, int *freg, int *stk) {
    if (is_fp) {
        if (*freg < 4) {
            s390_store_frame_f(c, (uint8_t)((*freg) * 2), disp);
            (*freg)++;
        } else {
            s390_load_frame_g(c, 0, 16 + (*stk) * 8);
            s390_store_frame_g(c, 0, disp);
            (*stk)++;
        }
        return;
    }
    if (*ireg < 5) {
        s390_store_frame_g(c, (uint8_t)(2 + (*ireg)), disp);
        (*ireg)++;
    } else {
        s390_load_frame_g(c, 0, 16 + (*stk) * 8);
        s390_store_frame_g(c, 0, disp);
        (*stk)++;
    }
}

void s390_emit_function(S390Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->defer_count = 0;
    ctx->has_return_slot = owned_record(fn->return_shape);
    ctx->return_slot_off = 0;
    ctx->epilogue_label = s390_new_label(ctx);

    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        bool sl = s390_is_slice(p->shape);
        bool rf = s390_is_ref_param(p->symbol);
        ctx->frame_size += sl ? 16 : 8;
        s390_add_var(ctx, (S390Var){p->symbol, ctx->frame_size, 0, sl ? 16 : 8, sl, rf, false});
    }
    if (ctx->has_return_slot) {
        ctx->frame_size += 8;
        ctx->return_slot_off = ctx->frame_size;
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int sz = s390_is_slice(sym->shape) ? 16 : shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        int32_t off = ctx->frame_size;
        int32_t boff = 0;
        if (sym->stack_buf_label != NULL && sym->stack_buf_size > 0) {
            int bsz = (sym->stack_buf_size + 15) & ~15;
            ctx->frame_size = (ctx->frame_size + 15) & ~15;
            ctx->frame_size += bsz;
            boff = ctx->frame_size;
        }
        s390_add_var(ctx, (S390Var){sym, off, boff, sz, s390_is_slice(sym->shape), false, false});
    }
    ctx->frame_size = (ctx->frame_size + 15) & ~15;

    TextBuffer *c = &ctx->code;
    s390_bind_label(ctx, label);
    s390_agfi(c, 15, -16);
    s390_rxy(c, 0xE3, 0x24, 14, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x24, 11, 0, 15, 0);
    s390_rre(c, 0xB904u, 11, 15);
    if (ctx->frame_size > 0) {
        s390_agfi(c, 15, -ctx->frame_size);
    }
    int ireg = 0;
    int freg = 0;
    int stk = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        S390Var *v = s390_find_var(ctx, p->symbol);
        if (v->is_slice) {
            save_param_slot(c, -v->offset, false, &ireg, &freg, &stk);
            save_param_slot(c, -v->offset + 8, false, &ireg, &freg, &stk);
        } else if (is_floating(p->type)) {
            save_param_slot(c, -v->offset, true, &ireg, &freg, &stk);
        } else {
            save_param_slot(c, -v->offset, false, &ireg, &freg, &stk);
        }
    }
    if (ctx->has_return_slot) {
        save_param_slot(c, -ctx->return_slot_off, false, &ireg, &freg, &stk);
    }
    s390_emit_stmt(ctx, fn->body);
    s390_bind_label(ctx, ctx->epilogue_label);
    s390_rre(c, 0xB904u, 15, 11);
    s390_rxy(c, 0xE3, 0x04, 14, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x04, 11, 0, 15, 0);
    s390_agfi(c, 15, 16);
    s390_be2(c, 0x07FEu);
}
