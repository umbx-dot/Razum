#include "verify/verify_internal.h"

#include <stdio.h>
#include <string.h>

bool v_add_ok(int64_t a, int64_t b, int64_t *out) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) {
        return false;
    }
    *out = (int64_t)((uint64_t)a + (uint64_t)b);
    return true;
}

bool v_sub_ok(int64_t a, int64_t b, int64_t *out) {
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) {
        return false;
    }
    *out = (int64_t)((uint64_t)a - (uint64_t)b);
    return true;
}

bool v_mul_ok(int64_t a, int64_t b, int64_t *out) {
    if (a == 0 || b == 0) {
        *out = 0;
        return true;
    }
    if (a > 0) {
        if (b > 0) { if (a > INT64_MAX / b) { return false; } }
        else { if (b < INT64_MIN / a) { return false; } }
    } else {
        if (b > 0) { if (a < INT64_MIN / b) { return false; } }
        else { if (a != 0 && b < INT64_MAX / a) { return false; } }
    }
    *out = (int64_t)((uint64_t)a * (uint64_t)b);
    return true;
}

void vtype_bounds(ValueType type, int64_t *lo, int64_t *hi) {
    switch (type) {
        case TYPE_BOOL: *lo = 0; *hi = 1; return;
        case TYPE_SBYTE: *lo = INT8_MIN; *hi = INT8_MAX; return;
        case TYPE_BYTE:
        case TYPE_CHAR: *lo = 0; *hi = UINT8_MAX; return;
        case TYPE_SHORT: *lo = INT16_MIN; *hi = INT16_MAX; return;
        case TYPE_USHORT: *lo = 0; *hi = UINT16_MAX; return;
        case TYPE_INT: *lo = INT32_MIN; *hi = INT32_MAX; return;
        case TYPE_UINT: *lo = 0; *hi = UINT32_MAX; return;
        case TYPE_ULONG: *lo = 0; *hi = INT64_MAX; return;
        default: *lo = INT64_MIN; *hi = INT64_MAX; return;
    }
}

void vstate_init(VState *s) {
    memset(s, 0, sizeof *s);
    for (int i = 0; i < V_MAX_VARS; i++) {
        for (int j = 0; j < V_MAX_VARS; j++) {
            s->diff[i][j] = i == j ? 0 : V_INF;
        }
    }
}

int vstate_find(const VState *s, const Symbol *sym, bool is_len) {
    for (int i = 0; i < s->count; i++) {
        if (s->vars[i].symbol == sym && s->vars[i].is_len == is_len) { return i; }
    }
    return -1;
}

int vstate_find_result(const VState *s) {
    for (int i = 0; i < s->count; i++) {
        if (s->vars[i].is_result) { return i; }
    }
    return -1;
}

int vstate_add_var(VState *s, const Symbol *sym, const char *name, ValueType type, bool is_param, bool is_len) {
    int existing = sym != NULL ? vstate_find(s, sym, is_len) : -1;
    if (existing >= 0) { return existing; }
    if (s->count >= V_MAX_VARS) { return -1; }
    int idx = s->count++;
    int64_t lo = 0;
    int64_t hi = 0;
    vtype_bounds(type, &lo, &hi);
    if (is_len && lo < 0) { lo = 0; }
    s->vars[idx] = (VVar){
        .symbol = sym, .name = name, .type = type, .is_param = is_param,
        .is_len = is_len, .lo = lo, .hi = hi, .type_min = lo, .type_max = hi,
    };
    for (int j = 0; j < s->count; j++) {
        s->diff[idx][j] = idx == j ? 0 : V_INF;
        s->diff[j][idx] = idx == j ? 0 : V_INF;
    }
    return idx;
}

void vstate_set_bounds(VState *s, int idx, int64_t lo, int64_t hi) {
    if (idx < 0 || idx >= s->count || s->unsat) { return; }
    if (lo > s->vars[idx].lo) { s->vars[idx].lo = lo; }
    if (hi < s->vars[idx].hi) { s->vars[idx].hi = hi; }
    if (s->vars[idx].lo > s->vars[idx].hi) { s->unsat = true; }
}

void vstate_add_diff(VState *s, int x, int y, int64_t c) {
    if (x < 0 || y < 0 || x >= s->count || y >= s->count || s->unsat) { return; }
    if (c < -V_INF) { c = -V_INF; }
    if (c > V_INF) { c = V_INF; }
    if (c < s->diff[x][y]) { s->diff[x][y] = c; }
    if (x == y && c < 0) { s->unsat = true; }
}

void vstate_kill_var(VState *s, int idx) {
    if (idx < 0 || idx >= s->count) { return; }
    s->vars[idx].lo = s->vars[idx].type_min;
    s->vars[idx].hi = s->vars[idx].type_max;
    for (int j = 0; j < s->count; j++) {
        if (j != idx) {
            s->diff[idx][j] = V_INF;
            s->diff[j][idx] = V_INF;
        }
    }
}

void vstate_close(VState *s) {
    if (s->unsat) { return; }
    int n = s->count;
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < n; i++) {
            int64_t dik = s->diff[i][k];
            if (dik >= V_INF) { continue; }
            for (int j = 0; j < n; j++) {
                int64_t dkj = s->diff[k][j];
                if (dkj >= V_INF) { continue; }
                int64_t sum = 0;
                if (v_add_ok(dik, dkj, &sum) && sum < s->diff[i][j]) {
                    s->diff[i][j] = sum < -V_INF ? -V_INF : sum;
                }
            }
            if (s->diff[i][i] < 0) { s->unsat = true; return; }
        }
    }
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            if (i == j || s->diff[i][j] >= V_INF) { continue; }
            int64_t bound = 0;
            if (v_add_ok(s->vars[j].hi, s->diff[i][j], &bound) && bound < s->vars[i].hi) {
                s->vars[i].hi = bound;
            }
            if (v_sub_ok(s->vars[i].lo, s->diff[i][j], &bound) && bound > s->vars[j].lo) {
                s->vars[j].lo = bound;
            }
        }
        if (s->vars[i].lo > s->vars[i].hi) { s->unsat = true; return; }
    }
}

void vstate_join(VState *dst, const VState *a, const VState *b) {
    if (a->unsat) { *dst = *b; return; }
    if (b->unsat) { *dst = *a; return; }
    int n = dst->count;
    if (a->count < n) { n = a->count; }
    if (b->count < n) { n = b->count; }
    dst->count = n;
    dst->unsat = false;
    for (int i = 0; i < n; i++) {
        dst->vars[i].lo = a->vars[i].lo < b->vars[i].lo ? a->vars[i].lo : b->vars[i].lo;
        dst->vars[i].hi = a->vars[i].hi > b->vars[i].hi ? a->vars[i].hi : b->vars[i].hi;
        for (int j = 0; j < n; j++) {
            dst->diff[i][j] = a->diff[i][j] > b->diff[i][j] ? a->diff[i][j] : b->diff[i][j];
        }
    }
}

bool vstate_solve_model(const VState *s, int64_t *vals) {
    VState work = *s;
    vstate_close(&work);
    if (work.unsat) { return false; }
    for (int i = 0; i < work.count; i++) {
        int64_t lo = work.vars[i].lo;
        int64_t hi = work.vars[i].hi;
        int64_t pick = (lo <= 0 && 0 <= hi) ? 0 : (lo <= 1 && 1 <= hi) ? 1 : (lo <= -1 && -1 <= hi) ? -1 : lo;
        vals[i] = pick;
        vstate_set_bounds(&work, i, pick, pick);
        vstate_close(&work);
        if (work.unsat) { return false; }
    }
    return true;
}

void vformat_model(const VState *s, const int64_t *vals, char *out, size_t cap) {
    out[0] = '\0';
    size_t pos = 0;
    for (int i = 0; i < s->count; i++) {
        if (!s->vars[i].is_param || s->vars[i].name == NULL) { continue; }
        int wrote = snprintf(out + pos, cap - pos, "%s%s = %lld", pos > 0 ? ", " : "",
                             s->vars[i].name, (long long)vals[i]);
        if (wrote > 0 && pos + (size_t)wrote < cap) { pos += (size_t)wrote; }
    }
}
