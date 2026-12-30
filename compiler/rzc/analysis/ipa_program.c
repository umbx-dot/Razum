#include "analysis/inline_internal.h"

#include <string.h>

#include "checking/checking.h"
#include "common/arena.h"
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

IpaTable *ipa_build(const Program *program) {
    if (program == NULL || program->functions.count <= 0) { return NULL; }
    int n = program->functions.count;
    IpaTable *ipa = arena_alloc(sizeof *ipa);
    ipa->count = n;
    ipa->funcs = arena_alloc((size_t)n * sizeof *ipa->funcs);
    ipa->flags = arena_alloc((size_t)n * sizeof *ipa->flags);
    ipa->param_esc = arena_alloc((size_t)n * sizeof *ipa->param_esc);
    ipa->stmts = arena_alloc((size_t)n * sizeof *ipa->stmts);
    ipa->priority = arena_alloc((size_t)n * sizeof *ipa->priority);
    memset(ipa->flags, 0, (size_t)n * sizeof *ipa->flags);
    memset(ipa->param_esc, 0, (size_t)n * sizeof *ipa->param_esc);
    memset(ipa->stmts, 0, (size_t)n * sizeof *ipa->stmts);
    memset(ipa->priority, 0, (size_t)n * sizeof *ipa->priority);
    int32_t *call_counts = arena_alloc((size_t)n * sizeof *call_counts);
    int32_t *loop_calls = arena_alloc((size_t)n * sizeof *loop_calls);
    memset(call_counts, 0, (size_t)n * sizeof *call_counts);
    memset(loop_calls, 0, (size_t)n * sizeof *loop_calls);
    for (int i = 0; i < n; i++) {
        const Function *fn = LIST_AT(program->functions, Function, i);
        ipa->funcs[i] = fn;
        if (fn->extern_dll != NULL || !fn->body_checked || fn->body == NULL) {
            ipa->flags[i] = IPA_IMPURE | IPA_WRITES_GLOBAL | IPA_HAS_ASM;
            ipa->param_esc[i] = 255u;
        }
    }
    IpaBuilder b = {.ipa = ipa, .call_counts = call_counts, .loop_calls = loop_calls};
    for (int i = 0; i < n; i++) {
        const Function *fn = ipa->funcs[i];
        if (fn->extern_dll == NULL && fn->body_checked && fn->body != NULL) {
            for (int p = 0; p < fn->parameters.count && p < 8; p++) {
                const Parameter *param = LIST_AT(fn->parameters, Parameter, p);
                if (param == NULL || param->symbol == NULL || param->symbol->address_taken ||
                    pointer_mode(param->shape) == POINTER_OWNED) {
                    ipa->param_esc[i] |= (1u << p);
                }
            }
            ipa_scan_stmt(&b, i, fn->body, 0);
        }
    }
#ifdef RAZUM_NATIVE_FRONTEND
    NativeIpaRequest req = {
        .fn_count = n, .edge_count = b.edge_count, .flags = ipa->flags, .param_esc = ipa->param_esc,
        .stmts = ipa->stmts, .call_counts = call_counts, .loop_calls = loop_calls,
        .edge_from = b.edge_from, .edge_to = b.edge_to, .edge_param_map = b.edge_pmap,
        .out_priority = ipa->priority,
    };
    rzc_ipa_solve(&req);
#else
    for (int i = 0; i < n; i++) {
        ipa->flags[i] |= IPA_IMPURE | IPA_WRITES_GLOBAL;
        ipa->param_esc[i] = 255u;
        if ((ipa->flags[i] & IPA_HAS_ASM) == 0 && ipa->stmts[i] > 0 && ipa->stmts[i] <= 24) {
            ipa->priority[i] = 100;
        }
    }
#endif
    return ipa;
}

bool ipa_is_pure(const IpaTable *ipa, const Function *fn) {
    int idx = ipa_find(ipa, fn);
    if (idx < 0) { return false; }
    return (ipa->flags[idx] & (IPA_IMPURE | IPA_WRITES_GLOBAL | IPA_ALLOCATES | IPA_HAS_ASM | IPA_HAS_INDIRECT)) == 0;
}

bool ipa_no_global_write(const IpaTable *ipa, const Function *fn) {
    int idx = ipa_find(ipa, fn);
    if (idx < 0) { return false; }
    return (ipa->flags[idx] & (IPA_WRITES_GLOBAL | IPA_HAS_ASM | IPA_HAS_INDIRECT)) == 0;
}

bool ipa_param_non_escaping(const IpaTable *ipa, const Function *fn, int param_index) {
    if (param_index < 0 || param_index >= 8) { return false; }
    int idx = ipa_find(ipa, fn);
    if (idx < 0) { return false; }
    return (ipa->param_esc[idx] & (1u << param_index)) == 0;
}

int ipa_inline_priority(const IpaTable *ipa, const Function *fn) {
    int idx = ipa_find(ipa, fn);
    return idx < 0 ? 0 : ipa->priority[idx];
}

bool ipa_is_recursive(const IpaTable *ipa, const Function *fn) {
    int idx = ipa_find(ipa, fn);
    return idx >= 0 && (ipa->flags[idx] & IPA_RECURSIVE) != 0;
}
