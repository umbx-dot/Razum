#include "codegen/codegen.h"

#include <inttypes.h>
#include <stdint.h>

#ifdef RAZUM_NATIVE_FRONTEND
#include "native_frontend.h"
#endif

typedef struct {
    int64_t magic;
    int shift;
    bool add;
} SignedMagic64;

static SignedMagic64 compute_signed_magic64(int64_t divisor) {
#ifdef RAZUM_NATIVE_FRONTEND
    int32_t shift = 0;
    int32_t add = 0;
    int64_t magic = rzc_signed_magic64(divisor, &shift, &add);
    return (SignedMagic64){magic, (int)shift, add != 0};
#else
    uint64_t ad = (uint64_t)divisor;
    uint64_t two63 = UINT64_C(1) << 63;
    uint64_t anc = two63 - 1ULL - (two63 % ad);
    int p = 63;
    uint64_t q1 = two63 / anc;
    uint64_t r1 = two63 - q1 * anc;
    uint64_t q2 = two63 / ad;
    uint64_t r2 = two63 - q2 * ad;
    uint64_t delta = 0;
    do {
        p++;
        q1 <<= 1;
        r1 <<= 1;
        if (r1 >= anc) {
            q1++;
            r1 -= anc;
        }
        q2 <<= 1;
        r2 <<= 1;
        if (r2 >= ad) {
            q2++;
            r2 -= ad;
        }
        delta = ad - r2;
    } while (q1 < delta || (q1 == delta && r1 == 0));
    uint64_t m = q2 + 1ULL;
    return (SignedMagic64){(int64_t)m, p - 64, m >= two63};
#endif
}

static bool emit_pow2_divrem(FunctionContext *context, Expression *left, ValueType type, Operator op, uint64_t divisor) {
    int shift = 0;
    for (uint64_t v = divisor; v > 1; v >>= 1) {
        shift++;
    }
    bool is_unsigned = type == TYPE_UINT || type == TYPE_ULONG;
    emit_int(context, left);
    if (shift == 0) {
        if (op == OP_REMAINDER) {
            emit(context, "xor eax, eax");
        }
        return true;
    }
    if (is_unsigned) {
        if (op == OP_DIVIDE) {
            emit(context, "shr rax, %d", shift);
        } else if (divisor - 1 <= INT32_MAX) {
            emit(context, "and rax, %" PRIu64, divisor - 1);
        } else {
            emit(context, "mov rcx, %" PRIu64, divisor - 1);
            emit(context, "and rax, rcx");
        }
        emit_narrow(context, type);
        return true;
    }
    if (op == OP_DIVIDE) {
        emit(context, "mov rcx, rax");
        emit(context, "sar rcx, 63");
        emit(context, "shr rcx, %d", 64 - shift);
        emit(context, "add rax, rcx");
        emit(context, "sar rax, %d", shift);
    } else if (divisor <= (UINT64_C(1) << 30)) {
        emit(context, "mov r11, rax");
        emit(context, "mov rcx, rax");
        emit(context, "sar rcx, 63");
        emit(context, "shr rcx, %d", 64 - shift);
        emit(context, "add rax, rcx");
        emit(context, "and rax, -%" PRIu64, divisor);
        emit(context, "sub r11, rax");
        emit(context, "mov rax, r11");
    } else {
        return false;
    }
    if (type == TYPE_INT) {
        emit_narrow(context, TYPE_INT);
    }
    return true;
}

static bool emit_const_strength(FunctionContext *context, Expression *expression) {
    Operator op = expression->binary.operator;
    bool commutative = op == OP_ADD || op == OP_MULTIPLY || op == OP_BIT_AND || op == OP_BIT_OR || op == OP_BIT_XOR;
    Expression *var = expression->binary.left;
    Expression *lit = expression->binary.right;
    if ((lit->kind != EXPRESSION_INT || lit->int_literal.too_large) && commutative &&
        var->kind == EXPRESSION_INT && !var->int_literal.too_large) {
        lit = var;
        var = expression->binary.right;
    }
    if (lit->kind != EXPRESSION_INT || lit->int_literal.too_large) {
        return false;
    }
    int64_t v = lit->int_literal.value;
    ValueType type = expression->type;
    if (op == OP_MULTIPLY) {
#ifdef RAZUM_NATIVE_FRONTEND
        int32_t param = 0;
        int32_t kind = rzc_const_mul_plan(v, &param);
        if (kind == 1) { emit_int(context, var); emit(context, "xor eax, eax"); return true; }
        if (kind == 2) { emit_int(context, var); emit_narrow(context, type); return true; }
        if (kind == 3) { emit_int(context, var); emit(context, "lea rax, [rax + rax*%d]", (int)param); emit_narrow(context, type); return true; }
        if (kind == 4) { emit_int(context, var); emit(context, "shl rax, %d", (int)param); emit_narrow(context, type); return true; }
        return false;
#else
        if (v == 0) { emit_int(context, var); emit(context, "xor eax, eax"); return true; }
        if (v == 1) { emit_int(context, var); emit_narrow(context, type); return true; }
        if (v == 3 || v == 5 || v == 9) {
            emit_int(context, var);
            emit(context, "lea rax, [rax + rax*%d]", (int)(v - 1));
            emit_narrow(context, type);
            return true;
        }
        if (v > 1 && ((uint64_t)v & ((uint64_t)v - 1)) == 0) {
            int shift = 0;
            for (uint64_t t = (uint64_t)v; t > 1; t >>= 1) shift++;
            emit_int(context, var);
            emit(context, "shl rax, %d", shift);
            emit_narrow(context, type);
            return true;
        }
        return false;
#endif
    }
    if ((op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR) && v == 0) {
        emit_int(context, var);
        emit_narrow(context, type);
        return true;
    }
    if (op == OP_BIT_AND && v == 0) {
        emit_int(context, var);
        emit(context, "xor eax, eax");
        return true;
    }
    if ((op == OP_ADD || op == OP_SUBTRACT) && v == 1) {
        emit_int(context, var);
        emit(context, op == OP_ADD ? "inc rax" : "dec rax");
        emit_narrow(context, type);
        return true;
    }
    return false;
}

bool emit_const_divide(FunctionContext *context, Expression *expression) {
    if (!context->program->optimize) {
        return false;
    }
    if (emit_const_strength(context, expression)) {
        return true;
    }
    Operator op = expression->binary.operator;
    if (op != OP_DIVIDE && op != OP_REMAINDER) {
        return false;
    }
    ValueType type = expression->type;
    if (type != TYPE_INT && type != TYPE_LONG && type != TYPE_UINT && type != TYPE_ULONG) {
        return false;
    }
    Expression *right = expression->binary.right;
    if (right->kind != EXPRESSION_INT || right->int_literal.too_large || right->int_literal.value <= 0) {
        return false;
    }
    uint64_t divisor = (uint64_t)right->int_literal.value;
    if ((divisor & (divisor - 1)) == 0) {
        return emit_pow2_divrem(context, expression->binary.left, type, op, divisor);
    }
    if (type == TYPE_UINT || type == TYPE_ULONG || divisor < 3) {
        return false;
    }
    SignedMagic64 m = compute_signed_magic64((int64_t)divisor);
    emit_int(context, expression->binary.left);
    emit(context, "mov r11, rax");
    emit(context, "mov rcx, %" PRId64, m.magic);
    emit(context, "imul rcx");
    if (m.add) {
        emit(context, "add rdx, r11");
    }
    if (m.shift > 0) {
        emit(context, "sar rdx, %d", m.shift);
    }
    emit(context, "mov rax, r11");
    emit(context, "shr rax, 63");
    emit(context, "add rax, rdx");
    if (op == OP_REMAINDER) {
        emit(context, "mov rcx, %" PRIu64, divisor);
        emit(context, "imul rax, rcx");
        emit(context, "sub r11, rax");
        emit(context, "mov rax, r11");
    }
    if (type == TYPE_INT) {
        emit_narrow(context, TYPE_INT);
    }
    return true;
}
