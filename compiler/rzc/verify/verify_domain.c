#include "verify/verify_internal.h"

#include <stdio.h>
#include <string.h>
#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

bool v_add_ok(int64_t a, int64_t b, int64_t *out) {
#ifdef RAZUM_NATIVE_FRONTEND
    NativeVerifyBinopRequest req = {
        .op = OP_ADD, .value_type = TYPE_LONG, .lhs_lo = a, .lhs_hi = a, .rhs_lo = b, .rhs_hi = b,
    };
    if (rzc_verify_interval_binop(&req) == 0 || req.overflow != 0) {
        return false;
    }
    *out = req.out_lo;
    return true;
#else
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) {
        return false;
    }
    *out = (int64_t)((uint64_t)a + (uint64_t)b);
    return true;
#endif
}

bool v_sub_ok(int64_t a, int64_t b, int64_t *out) {
#ifdef RAZUM_NATIVE_FRONTEND
    NativeVerifyBinopRequest req = {
        .op = OP_SUBTRACT, .value_type = TYPE_LONG, .lhs_lo = a, .lhs_hi = a, .rhs_lo = b, .rhs_hi = b,
    };
    if (rzc_verify_interval_binop(&req) == 0 || req.overflow != 0) {
        return false;
    }
    *out = req.out_lo;
    return true;
#else
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) {
        return false;
    }
    *out = (int64_t)((uint64_t)a - (uint64_t)b);
    return true;
#endif
}

bool v_mul_ok(int64_t a, int64_t b, int64_t *out) {
#ifdef RAZUM_NATIVE_FRONTEND
    NativeVerifyBinopRequest req = {
        .op = OP_MULTIPLY, .value_type = TYPE_LONG, .lhs_lo = a, .lhs_hi = a, .rhs_lo = b, .rhs_hi = b,
    };
    if (rzc_verify_interval_binop(&req) == 0 || req.overflow != 0) {
        return false;
    }
    *out = req.out_lo;
    return true;
#else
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
#endif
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
#ifdef RAZUM_NATIVE_FRONTEND
    int n = s->count;
    if (n <= 0) { return; }
    int64_t lo[V_MAX_VARS];
    int64_t hi[V_MAX_VARS];
    for (int i = 0; i < n; i++) {
        lo[i] = s->vars[i].lo;
        hi[i] = s->vars[i].hi;
    }
    NativeVerifyDbmRequest req = {
        .count = n, .stride = V_MAX_VARS, .inf = V_INF,
        .diff = &s->diff[0][0], .lo = lo, .hi = hi, .unsat = 0,
    };
    if (rzc_verify_dbm_close(&req) != 0 || req.unsat != 0) {
        s->unsat = true;
        return;
    }
    for (int i = 0; i < n; i++) {
        s->vars[i].lo = lo[i];
        s->vars[i].hi = hi[i];
    }
#else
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
#endif
}

void vstate_join(VState *dst, const VState *a, const VState *b) {
    if (a->unsat) { *dst = *b; return; }
    if (b->unsat) { *dst = *a; return; }
    int n = dst->count;
    if (a->count < n) { n = a->count; }
    if (b->count < n) { n = b->count; }
    dst->count = n;
    dst->unsat = false;
#ifdef RAZUM_NATIVE_FRONTEND
    if (n <= 0) { return; }
    int64_t alo[V_MAX_VARS], ahi[V_MAX_VARS], blo[V_MAX_VARS], bhi[V_MAX_VARS];
    int64_t dlo[V_MAX_VARS], dhi[V_MAX_VARS];
    for (int i = 0; i < n; i++) {
        alo[i] = a->vars[i].lo; ahi[i] = a->vars[i].hi;
        blo[i] = b->vars[i].lo; bhi[i] = b->vars[i].hi;
    }
    NativeVerifyDbmJoinRequest req = {
        .count = n, .stride = V_MAX_VARS, .a_unsat = 0, .b_unsat = 0,
        .a_diff = (int64_t *)&a->diff[0][0], .b_diff = (int64_t *)&b->diff[0][0],
        .dst_diff = &dst->diff[0][0],
        .a_lo = alo, .a_hi = ahi, .b_lo = blo, .b_hi = bhi, .dst_lo = dlo, .dst_hi = dhi,
    };
    rzc_verify_dbm_join(&req);
    for (int i = 0; i < n; i++) {
        dst->vars[i].lo = dlo[i];
        dst->vars[i].hi = dhi[i];
    }
#else
    for (int i = 0; i < n; i++) {
        dst->vars[i].lo = a->vars[i].lo < b->vars[i].lo ? a->vars[i].lo : b->vars[i].lo;
        dst->vars[i].hi = a->vars[i].hi > b->vars[i].hi ? a->vars[i].hi : b->vars[i].hi;
        for (int j = 0; j < n; j++) {
            dst->diff[i][j] = a->diff[i][j] > b->diff[i][j] ? a->diff[i][j] : b->diff[i][j];
        }
    }
#endif
}

bool vstate_solve_model(const VState *s, int64_t *vals) {
    VState work = *s;
#ifdef RAZUM_NATIVE_FRONTEND
    if (work.unsat) { return false; }
    int n = work.count;
    if (n <= 0) { return true; }
    int64_t lo[V_MAX_VARS], hi[V_MAX_VARS];
    for (int i = 0; i < n; i++) {
        lo[i] = work.vars[i].lo;
        hi[i] = work.vars[i].hi;
    }
    NativeVerifyDbmSolveRequest req = {
        .count = n, .stride = V_MAX_VARS, .inf = V_INF,
        .diff = &work.diff[0][0], .lo = lo, .hi = hi, .out_vals = vals, .unsat = 0,
    };
    return rzc_verify_dbm_solve(&req) != 0;
#else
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
#endif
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
