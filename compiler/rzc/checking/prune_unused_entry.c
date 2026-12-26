#include "checking/prune_unused_internal.h"

#include <stdlib.h>
#include <string.h>

#include "common/diagnostics.h"

static void report_unused_local(const Symbol *sym, int kind, bool has_asm) {
    if (sym->is_multi_return) {
        if (kind == 2) {
            compile_warning(sym->line, sym->column,
                            "unused return value '%s'; kept the call for its remaining values and stripped '%s' from compiled output (use '_' to discard explicitly)",
                            sym->name, sym->name);
        } else if (owns_storage(sym->shape)) {
            compile_warning(sym->line, sym->column,
                            "unused return value '%s'; discarded its value and scheduled automatic cleanup so nothing leaks (use '_' to discard explicitly)",
                            sym->name);
        } else {
            compile_warning(sym->line, sym->column,
                            "unused return value '%s'; discarded its value (use '_' to discard explicitly)",
                            sym->name);
        }
    } else if (!has_asm) {
        if (kind == 1) {
            compile_warning(sym->line, sym->column,
                            "unused variable '%s'; stripped dead storage from compiled output (use '_' to silence)",
                            sym->name);
        } else if (kind == 2) {
            compile_warning(sym->line, sym->column,
                            "unused variable '%s'; kept the initializer call for side effects and stripped '%s' from compiled output",
                            sym->name, sym->name);
        } else if (owns_storage(sym->shape)) {
            compile_warning(sym->line, sym->column,
                            "unused variable '%s'; value is never read and will be released automatically",
                            sym->name);
        } else {
            compile_warning(sym->line, sym->column,
                            "unused variable '%s'; value is never read",
                            sym->name);
        }
    }
}

void prune_unused_locals(Function *function) {
    if (function == NULL || function->body == NULL) {
        return;
    }
    prune_unused_unreachable_and_self_assign(function, function->body);
    if (function->locals.count == 0) {
        return;
    }
    int count = function->locals.count;
    int *reads = calloc((size_t)count, sizeof *reads);
    int *writes = calloc((size_t)count, sizeof *writes);
    if (reads == NULL || writes == NULL) {
        free(reads);
        free(writes);
        return;
    }
    LocalUsage usage = {function, reads, writes, false};
    prune_unused_scan_stmt_usage(&usage, function->body);

    bool any_dead = false;
    for (int i = 0; i < count; i++) {
        Symbol *sym = LIST_AT(function->locals, Symbol, i);
        if (sym->name == NULL || sym->name[0] == '@' || strcmp(sym->name, "_") == 0) {
            continue;
        }
        if (reads[i] != 0) {
            continue;
        }
        int kind = !usage.has_asm && !sym->address_taken && !owns_storage(sym->shape) && writes[i] == 0
            ? prune_unused_classify_declaration(function->body, sym)
            : 0;
        if (kind != 0) {
            sym->is_dead = true;
            any_dead = true;
        }
        if (!function->is_library) {
            report_unused_local(sym, kind, usage.has_asm);
        }
    }

    if (any_dead) {
        prune_unused_strip_dead_declarations(function->body);
        int kept = 0;
        for (int i = 0; i < function->locals.count; i++) {
            Symbol *sym = LIST_AT(function->locals, Symbol, i);
            if (!sym->is_dead) {
                function->locals.items[kept++] = sym;
            }
        }
        function->locals.count = kept;
    }

    free(reads);
    free(writes);
}
