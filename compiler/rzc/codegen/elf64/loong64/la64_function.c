#include "codegen/elf64/loong64/la64_internal.h"

#include <string.h>

bool la64_skip_builtin(const Function *fn) {
    if (fn->is_library && fn->source_path != NULL &&
        (strstr(fn->source_path, "/libraries/os/filesystem/") != NULL ||
         strstr(fn->source_path, "/libraries/os/linux/") != NULL ||
         strstr(fn->source_path, "/libraries/threads/") != NULL ||
         strstr(fn->source_path, "/libraries/time/linux/") != NULL)) {
        return true;
    }
    return strcmp(fn->name, "os__Exit") == 0 || strcmp(fn->name, "__rz_panic") == 0 ||
           strcmp(fn->name, "os__Getpid") == 0 || strcmp(fn->name, "os__Getenv") == 0 ||
           strcmp(fn->name, "os__Remove") == 0 || strcmp(fn->name, "os__Mkdir") == 0 ||
           strcmp(fn->name, "os__MkdirAll") == 0 || strcmp(fn->name, "os__ReadFile") == 0 ||
           strcmp(fn->name, "os__WriteFile") == 0 || strcmp(fn->name, "os__AppendFile") == 0 ||
           strcmp(fn->name, "os__Exists") == 0 || strcmp(fn->name, "os__IsDir") == 0 ||
           strcmp(fn->name, "os__IsFile") == 0 || strcmp(fn->name, "os__FileSize") == 0 ||
           strcmp(fn->name, "os__Rename") == 0 || strcmp(fn->name, "os__RemoveDir") == 0 ||
           strcmp(fn->name, "os__Getwd") == 0 || strcmp(fn->name, "os__Chdir") == 0 ||
           strcmp(fn->name, "__rz_go_spawn") == 0 || strcmp(fn->name, "__rz_coro_spawn") == 0 ||
           strcmp(fn->name, "time__NowUnixMs") == 0 || strcmp(fn->name, "time__NowMonotonicNs") == 0 ||
           strcmp(fn->name, "time_monotonic_ns") == 0 || strcmp(fn->name, "time__Sleep") == 0 ||
           strcmp(fn->name, "system_call") == 0 || strcmp(fn->name, "system_call6") == 0 ||
           strcmp(fn->name, "length") == 0 || strcmp(fn->name, "sqrt") == 0 ||
           strcmp(fn->name, "fmt__Println") == 0 || strcmp(fn->name, "fmt__Print") == 0;
}

void la64_emit_function(LA64Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->epilogue_label = la64_new_label(ctx);

    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        ctx->frame_size += la64_is_slice(p->shape) ? 16 : 8;
        la64_add_var(ctx, (LA64Var){p->symbol, ctx->frame_size, la64_is_slice(p->shape)});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        la64_add_var(ctx, (LA64Var){sym, ctx->frame_size, la64_is_slice(sym->shape)});
    }
    ctx->frame_size = (ctx->frame_size + 15) & ~15;

    TextBuffer *c = &ctx->code;
    la64_bind_label(ctx, label);
    la64_b4(c, 0x02FFC063u);
    la64_b4(c, 0x29C02061u);
    la64_b4(c, 0x29C00076u);
    la64_b4(c, 0x00150076u);
    if (ctx->frame_size > 0) {
        if (ctx->frame_size <= 2047) {
            uint32_t imm = (uint32_t)(-ctx->frame_size) & 0xFFFu;
            la64_b4(c, 0x02C00063u | (imm << 10));
        } else {
            la64_li64(c, 12, (uint64_t)ctx->frame_size);
            la64_b4(c, 0x0011B063u);
        }
    }
    int ireg = 4;
    int freg = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        LA64Var *v = la64_find_var(ctx, p->symbol);
        la64_sub_fp(c, 12, v->offset);
        if (la64_is_slice(p->shape)) {
            la64_b4(c, 0x29C00180u | (uint32_t)ireg++);
            la64_b4(c, 0x29C02180u | (uint32_t)ireg++);
        } else if (is_floating(p->type)) {
            la64_b4(c, 0x2BC00180u | (uint32_t)freg++);
        } else {
            la64_b4(c, 0x29C00180u | (uint32_t)ireg++);
        }
    }
    la64_emit_stmt(ctx, fn->body);
    la64_bind_label(ctx, ctx->epilogue_label);
    la64_b4(c, 0x001502C3u);
    la64_b4(c, 0x28C02061u);
    la64_b4(c, 0x28C00076u);
    la64_b4(c, 0x02C04063u);
    la64_b4(c, 0x4C000020u);
}
