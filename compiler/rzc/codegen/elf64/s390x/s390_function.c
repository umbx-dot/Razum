#include "codegen/elf64/s390x/s390_internal.h"

#include <string.h>

bool s390_skip_builtin(const Function *fn) {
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

void s390_emit_function(S390Ctx *ctx, const Function *fn, int label) {
    ctx->cur_fn = fn;
    ctx->var_count = 0;
    ctx->frame_size = 0;
    ctx->loop_depth = 0;
    ctx->epilogue_label = s390_new_label(ctx);

    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        ctx->frame_size += s390_is_slice(p->shape) ? 16 : 8;
        s390_add_var(ctx, (S390Var){p->symbol, ctx->frame_size, s390_is_slice(p->shape)});
    }
    for (int i = 0; i < fn->locals.count; i++) {
        const Symbol *sym = LIST_AT(fn->locals, Symbol, i);
        int sz = shape_size(sym->shape);
        if (sz < 8) { sz = 8; }
        sz = (sz + 7) & ~7;
        ctx->frame_size += sz;
        s390_add_var(ctx, (S390Var){sym, ctx->frame_size, s390_is_slice(sym->shape)});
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
    int ireg = 2;
    for (int i = 0; i < fn->parameters.count; i++) {
        const Parameter *p = LIST_AT(fn->parameters, Parameter, i);
        S390Var *v = s390_find_var(ctx, p->symbol);
        if (s390_is_slice(p->shape)) {
            s390_rxy(c, 0xE3, 0x24, (uint8_t)ireg++, 0, 11, -v->offset);
            s390_rxy(c, 0xE3, 0x24, (uint8_t)ireg++, 0, 11, -v->offset + 8);
        } else {
            s390_rxy(c, 0xE3, 0x24, (uint8_t)ireg++, 0, 11, -v->offset);
        }
    }
    s390_emit_stmt(ctx, fn->body);
    s390_bind_label(ctx, ctx->epilogue_label);
    s390_rre(c, 0xB904u, 15, 11);
    s390_rxy(c, 0xE3, 0x04, 14, 0, 15, 8);
    s390_rxy(c, 0xE3, 0x04, 11, 0, 15, 0);
    s390_agfi(c, 15, 16);
    s390_be2(c, 0x07FEu);
}
