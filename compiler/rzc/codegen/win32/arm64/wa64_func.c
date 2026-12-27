#include "codegen/win32/arm64/wa64_internal.h"

bool wa64_skip_builtin(const Function *fn) {
    if (fn->is_library && fn->source_path != NULL &&
        (strncmp(fn->source_path, "<rzc>/libraries/os/filesystem/", 30) == 0 ||
         strncmp(fn->source_path, "<rzc>/libraries/os/windows/", 27) == 0 ||
         strncmp(fn->source_path, "<rzc>/libraries/threads/", 24) == 0 ||
         strncmp(fn->source_path, "<rzc>/libraries/time/windows/", 29) == 0)) {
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
           strcmp(fn->name, "time_monotonic_ns") == 0 ||
           strcmp(fn->name, "length") == 0 || strcmp(fn->name, "sqrt") == 0 ||
           strcmp(fn->name, "time__Sleep") == 0 ||
           strcmp(fn->name, "fmt__Println") == 0 || strcmp(fn->name, "fmt__Print") == 0;
}

void wa64_emit_function(WA64Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->epilogue_label = wa64_new_label(ctx);

    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        int sz = wa64_is_slice(p->shape) ? 16 : 8;
        ctx->frame_size += sz;
        wa64_add_var(ctx, (WA64Var){p->symbol, ctx->frame_size, wa64_is_slice(p->shape)});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int sz = shape_size(sym->shape);
        if (sz < 8) {
            sz = 8;
        }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        wa64_add_var(ctx, (WA64Var){sym, ctx->frame_size, wa64_is_slice(sym->shape)});
    }
    ctx->frame_size = (ctx->frame_size + 15) & ~15;

    TextBuffer *c = &ctx->code;
    wa64_bind_label(ctx, label);
    wa64_b4(c, 0xA9BF7BFDu);
    wa64_b4(c, 0x910003FDu);
    if (ctx->frame_size > 0) {
        if (ctx->frame_size < 4096) {
            wa64_b4(c, 0xD10003FFu | ((uint32_t)ctx->frame_size << 10));
        } else {
            wa64_mov_imm(c, 9, (uint64_t)ctx->frame_size);
            wa64_b4(c, 0xCB2963FFu);
        }
    }
    int ireg = 0;
    int freg = 0;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        WA64Var *v = wa64_find_var(ctx, p->symbol);
        wa64_sub_fp(c, 9, v->offset);
        if (wa64_is_slice(p->shape)) {
            wa64_b4(c, 0xF9000120u | (uint32_t)ireg++);
            wa64_b4(c, 0xF9000520u | (uint32_t)ireg++);
        } else if (is_floating(p->type)) {
            wa64_b4(c, 0xFD000120u | (uint32_t)freg++);
        } else {
            wa64_b4(c, 0xF9000120u | (uint32_t)ireg++);
        }
    }
    wa64_emit_stmt(ctx, fn->body);
    wa64_bind_label(ctx, ctx->epilogue_label);
    wa64_b4(c, 0x910003BFu);
    wa64_b4(c, 0xA8C17BFDu);
    wa64_b4(c, 0xD65F03C0u);
}
