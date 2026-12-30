#include "codegen/elf64/ppc64/ppc_internal.h"

#include <string.h>

static bool ppc_is_path_skip(const char *p) {
    if (p == NULL) {
        return false;
    }
    static const char *const paths[] = {
        "<rzc>/libraries/os/linux/system_call.rz",
        "<rzc>/libraries/os/linux/system_call6.rz",
        "<rzc>/libraries/os/linux/read_clock.rz",
        "<rzc>/libraries/os/linux/environment_entries.rz",
        "<rzc>/libraries/os/filesystem/file/file_copy_bytes.rz",
        "<rzc>/libraries/threads/atomic/atomic_load.rz",
        "<rzc>/libraries/threads/atomic/atomic_store.rz",
        "<rzc>/libraries/threads/atomic/atomic_add.rz",
        "<rzc>/libraries/threads/atomic/atomic_exchange.rz",
        "<rzc>/libraries/threads/atomic/atomic_compare_exchange.rz",
        "<rzc>/libraries/threads/atomic/atomic_pause.rz",
        "<rzc>/libraries/threads/system/linux/futex_load.rz",
        "<rzc>/libraries/threads/system/linux/futex_exchange.rz",
        "<rzc>/libraries/threads/system/linux/futex_compare_exchange.rz",
        "<rzc>/libraries/threads/system/linux/futex_begin_wait.rz",
        "<rzc>/libraries/threads/system/linux/futex_end_wait.rz",
        "<rzc>/libraries/threads/system/linux/futex_advance_if_waiting.rz",
        "<rzc>/libraries/threads/thread/linux/thread_clone.rz",
        "<rzc>/libraries/text/length.rz",
        "<rzc>/libraries/text/compare.rz",
        "<rzc>/libraries/text/copy.rz",
        "<rzc>/libraries/text/concat.rz",
        "<rzc>/libraries/text/find_char.rz",
        "<rzc>/libraries/text/int_to_text.rz",
        "<rzc>/libraries/text/ulong_to_text.rz",
        "<rzc>/libraries/text/double_to_text.rz",
        "<rzc>/libraries/text/parse_int.rz",
        "<rzc>/libraries/text/parse_double.rz",
        "<rzc>/libraries/text/checked/text_find_byte.rz",
        "<rzc>/libraries/http/memory/http_find.rz",
        "<rzc>/libraries/http/memory/http_copy.rz",
        "<rzc>/libraries/http/server/linux/http_signal_action.rz",
        "<rzc>/libraries/http/client/linux/http_https_image.rz",
        "<rzc>/libraries/archive/backend/image/archive_image.rz",
        "<rzc>/libraries/json/strings/json_ascii_end.rz",
        "<rzc>/libraries/stdio/errors/write_error.rz",
        "<rzc>/libraries/stdio/input/linux/read_input_byte.rz",
        "<rzc>/libraries/stdio/input/read_input.rz",
        "<rzc>/libraries/stdio/input/read_int.rz",
        "<rzc>/libraries/stdio/input/read_long.rz",
        "<rzc>/libraries/stdio/input/read_double.rz",
        "<rzc>/libraries/stdio/output/flush_output.rz",
        "<rzc>/libraries/stdio/output/print_char.rz",
        "<rzc>/libraries/stdio/output/print_chars.rz",
        "<rzc>/libraries/stdio/output/print_double.rz",
        "<rzc>/libraries/stdio/output/print_float.rz",
        "<rzc>/libraries/stdio/output/print_long.rz",
        "<rzc>/libraries/stdio/output/print_string.rz",
        "<rzc>/libraries/stdio/output/print_ulong.rz",
        "<rzc>/libraries/stdio/output/write_char.rz",
        "<rzc>/libraries/stdio/output/write_chars.rz",
        "<rzc>/libraries/stdio/output/write_double.rz",
        "<rzc>/libraries/stdio/output/write_float.rz",
        "<rzc>/libraries/stdio/output/write_formatted_text.rz",
        "<rzc>/libraries/stdio/output/write_long.rz",
        "<rzc>/libraries/stdio/output/write_string.rz",
        "<rzc>/libraries/stdio/output/write_ulong.rz",
        "<rzc>/libraries/stdio/output/linux/print_line.rz",
        "<rzc>/libraries/crypt/cipher/linux/aes_cpu_features.rz",
        "<rzc>/libraries/crypt/hash/linux/sha256_cpu_features.rz",
        "<rzc>/libraries/crypt/cipher/linux/aes_encrypt_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_multiply_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_ctr_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_ghash_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_table_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_seal_hardware.rz",
        "<rzc>/libraries/crypt/cipher/linux/gcm_seal_vaes_hardware.rz",
        "<rzc>/libraries/crypt/hash/linux/sha256_blocks_hardware.rz",
        "<rzc>/libraries/math/real/sqrt.rz",
        "<rzc>/libraries/math/real/floor/native-arm64/floor.rz",
        "<rzc>/libraries/math/real/floor/native-x64/floor.rz",
        "<rzc>/libraries/math/real/ceil.rz",
        "<rzc>/libraries/math/real/trunc.rz",
        "<rzc>/libraries/gui/render/linux/native-non-x64/gui_fill_pixels.rz",
        "<rzc>/libraries/gui/wayland/linux/native-non-x64/gui_wl_copy_pixels.rz",
    };
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        if (strcmp(p, paths[i]) == 0) {
            return true;
        }
    }
    return false;
}

bool ppc_skip_builtin(const Function *fn) {
    if (fn->is_library && ppc_is_path_skip(fn->source_path)) {
        return true;
    }
    const char *n = fn->name;
    return strcmp(n, "os__Exit") == 0 || strcmp(n, "__rz_panic") == 0 ||
           strcmp(n, "os__Getpid") == 0 || strcmp(n, "os__Getenv") == 0 ||
           strcmp(n, "os__Remove") == 0 || strcmp(n, "os__Mkdir") == 0 ||
           strcmp(n, "os__MkdirAll") == 0 || strcmp(n, "os__ReadFile") == 0 ||
           strcmp(n, "os__WriteFile") == 0 || strcmp(n, "os__AppendFile") == 0 ||
           strcmp(n, "os__Exists") == 0 || strcmp(n, "os__IsDir") == 0 ||
           strcmp(n, "os__IsFile") == 0 || strcmp(n, "os__FileSize") == 0 ||
           strcmp(n, "os__Rename") == 0 || strcmp(n, "os__RemoveDir") == 0 ||
           strcmp(n, "os__Getwd") == 0 || strcmp(n, "os__Chdir") == 0 ||
           strcmp(n, "__rz_go_spawn") == 0 || strcmp(n, "__rz_coro_spawn") == 0 ||
           strcmp(n, "time__NowUnixMs") == 0 || strcmp(n, "time__NowMonotonicNs") == 0 ||
           strcmp(n, "time_monotonic_ns") == 0 || strcmp(n, "time__Sleep") == 0 ||
           strcmp(n, "system_call") == 0 || strcmp(n, "system_call6") == 0 ||
           strcmp(n, "fmt__Println") == 0 || strcmp(n, "fmt__Print") == 0;
}

bool ppc_emit_call_sys(PPCCtx *ctx, const Expression *expr) {
    const char *name = expr->call.name;
    if (name == NULL) {
        return false;
    }
    int argc = expr->call.arguments.count;
    if ((strcmp(name, "system_call") == 0 || strcmp(name, "system_call6") == 0) && argc >= 1) {
        for (int i = 0; i < argc; i++) {
            ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, i));
            ppc_push_a0(ctx);
        }
        for (int i = argc - 1; i >= 1; i--) {
            ppc_pop_reg(ctx, (uint8_t)(2 + i));
        }
        ppc_pop_reg(ctx, PPC_R0);
        for (int i = argc - 1; i < 6; i++) {
            ppc_li64(ctx, (uint8_t)(3 + i), 0);
        }
        ppc_syscall(ctx);
        return true;
    }
    if (strcmp(name, "linux_read_clock") == 0 && argc == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        ppc_li64(ctx, PPC_R0, 246);
        ppc_syscall(ctx);
        return true;
    }
    if (strcmp(name, "environment_entries") == 0 && argc == 0) {
        ppc_adr_data(ctx, PPC_A0, ctx->envp_off);
        ppc_ld(ctx, PPC_A0, PPC_A0, 0);
        return true;
    }
    if ((strcmp(name, "file_copy_bytes") == 0 || strcmp(name, "http_copy") == 0) && argc == 3) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 2));
        ppc_mr(ctx, PPC_A2, PPC_A0);
        ppc_pop_a1(ctx);
        ppc_pop_a0(ctx);
        ppc_bl(ctx, ctx->rt_memcpy);
        return true;
    }
    if (strcmp(name, "http_signal_action") == 0 && argc == 2) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_push_a0(ctx);
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 1));
        ppc_mr(ctx, PPC_A1, PPC_A0);
        ppc_pop_a0(ctx);
        ppc_std(ctx, PPC_A1, PPC_A0, 0);
        ppc_li64(ctx, PPC_T1, 0x10000000ULL);
        ppc_std(ctx, PPC_T1, PPC_A0, 8);
        return true;
    }
    if ((strcmp(name, "http_https_image") == 0 || strcmp(name, "archive_image") == 0) && argc == 1) {
        ppc_emit_expr(ctx, LIST_AT(expr->call.arguments, Expression, 0));
        ppc_li64(ctx, PPC_T1, 0);
        ppc_std(ctx, PPC_T1, PPC_A0, 0);
        ppc_li64(ctx, PPC_A0, 0);
        return true;
    }
    if (strcmp(name, "aes_cpu_features") == 0 || strcmp(name, "sha256_cpu_features") == 0) {
        ppc_li64(ctx, PPC_A0, 0);
        return true;
    }
    if (strcmp(name, "aes_encrypt_hardware") == 0 || strcmp(name, "gcm_multiply_hardware") == 0 ||
        strcmp(name, "gcm_ctr_hardware") == 0 || strcmp(name, "gcm_ghash_hardware") == 0 ||
        strcmp(name, "gcm_table_hardware") == 0 || strcmp(name, "gcm_seal_hardware") == 0 ||
        strcmp(name, "gcm_seal_vaes_hardware") == 0 || strcmp(name, "sha256_blocks_hardware") == 0) {
        ppc_emit(ctx, 0x7FE00008u);
        return true;
    }
    if (strcmp(name, "gui_fill_pixels") == 0 || strcmp(name, "gui_wl_copy_pixels") == 0) {
        return true;
    }
    return ppc_emit_call_text(ctx, expr);
}
