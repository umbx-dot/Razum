#include "codegen/win32/x86/w32_internal.h"

bool w32_skip_builtin(const Function *fn) {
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

void w32_emit_function(W32Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->epilogue_label = w32_new_label(ctx);

    int32_t param_off = 8;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        if (w32_is_slice(p->shape)) {
            ctx->frame_size += 16;
            w32_add_var(ctx, (W32Var){p->symbol, -ctx->frame_size, true});
            param_off += 8;
        } else if (is_floating(p->type)) {
            w32_add_var(ctx, (W32Var){p->symbol, param_off, false});
            param_off += 8;
        } else {
            w32_add_var(ctx, (W32Var){p->symbol, param_off, false});
            param_off += 4;
        }
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int sz = shape_size(sym->shape);
        if (sz < 8) {
            sz = 8;
        }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        w32_add_var(ctx, (W32Var){sym, -ctx->frame_size, w32_is_slice(sym->shape)});
    }
    ctx->frame_size = (ctx->frame_size + 15) & ~15;

    TextBuffer *c = &ctx->code;
    w32_bind_label(ctx, label);
    w32_b1(c, 0x55);
    w32_b1(c, 0x89); w32_b1(c, 0xE5);
    w32_sub_esp(c, ctx->frame_size);

    int32_t sp_off = 8;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        if (w32_is_slice(p->shape)) {
            W32Var *v = w32_find_var(ctx, p->symbol);
            w32_b1(c, 0x8B); w32_b1(c, 0x85); w32_b4(c, (uint32_t)sp_off);
            w32_lea_ebp(c, 1, v->offset);
            w32_b1(c, 0x89); w32_b1(c, 0x01);
            w32_b1(c, 0x8B); w32_b1(c, 0x85); w32_b4(c, (uint32_t)(sp_off + 4));
            w32_b1(c, 0x89); w32_b1(c, 0x41); w32_b1(c, 0x08);
            sp_off += 8;
        } else {
            sp_off += is_floating(p->type) ? 8 : 4;
        }
    }

    w32_emit_stmt(ctx, fn->body);
    w32_bind_label(ctx, ctx->epilogue_label);
    w32_b1(c, 0x89); w32_b1(c, 0xEC);
    w32_b1(c, 0x5D);
    w32_b1(c, 0xC3);
}
