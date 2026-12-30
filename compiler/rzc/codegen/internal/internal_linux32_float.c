#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <string.h>

#include "checking/checking.h"

void internal_linux32_float_literal(InternalProgram *program, double value, bool single) {
    if (single) {
        float narrow = (float)value;
        uint32_t bits = 0;
        memcpy(&bits, &narrow, sizeof bits);
        internal_instruction(program, bits == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, bits);
        return;
    }
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    uint32_t lo = (uint32_t)bits;
    uint32_t hi = (uint32_t)(bits >> 32);
    internal_instruction(program, lo == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, lo);
    internal_instruction(program, hi == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RCX, hi);
}

void internal_linux32_push_wide(InternalProgram *program) {
    bool big = internal_linux32_big_endian(program->cpu);
    internal_instruction(program, ENCODER_PUSH, big ? ENCODER_RCX : ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, big ? ENCODER_RAX : ENCODER_RCX, 4);
    program->spills++;
}

bool internal_linux32_float_call1(InternalProgram *program, const char *name, bool wide_arg) {
    if (program->cpu == TARGET_CPU_ARM32HF) {
        if (strcmp(name, "sf_f32_to_f64") == 0) {
            internal_instruction(program, ENCODER_ARM32_VFP, 4, 0);
            return true;
        }
        if (strcmp(name, "sf_f64_to_f32") == 0) {
            internal_instruction(program, ENCODER_ARM32_VFP, 5, 0);
            return true;
        }
    }
    const Function *fn = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, name);
    if (fn == NULL || program->spills >= 32) {
        return false;
    }
    if (wide_arg) {
        internal_linux32_push_wide(program);
    } else {
        internal_linux32_save(program, false);
    }
    internal_call(program, internal_function_label(program, fn));
    program->spills--;
    internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    return true;
}

bool internal_linux32_float_apply(InternalProgram *program, Operator op, ValueType result_type) {
    if (program->cpu == TARGET_CPU_ARM32HF) {
        int kind = op == OP_ADD ? 0 : op == OP_SUBTRACT ? 1 : op == OP_MULTIPLY ? 2 : op == OP_DIVIDE ? 3 : -1;
        if (kind < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_ARM32_VFP, kind, 0);
        program->spills--;
        if (result_type == TYPE_FLOAT) {
            internal_instruction(program, ENCODER_ARM32_VFP, 5, 0);
        }
        return true;
    }
    const char *name = NULL;
    switch (op) {
        case OP_ADD: name = "sf_add64"; break;
        case OP_SUBTRACT: name = "sf_sub64"; break;
        case OP_MULTIPLY: name = "sf_mul64"; break;
        case OP_DIVIDE: name = "sf_div64"; break;
        default: return false;
    }
    const Function *fn = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, name);
    if (fn == NULL || program->spills >= 32) {
        return false;
    }
    internal_linux32_push_wide(program);
    internal_call(program, internal_function_label(program, fn));
    program->spills -= 2;
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    return result_type == TYPE_FLOAT ? internal_linux32_float_call1(program, "sf_f64_to_f32", true) : true;
}

bool internal_linux32_float_compare(InternalProgram *program, const Expression *value, int label) {
    if (program->cpu == TARGET_CPU_ARM32HF) {
        if (program->spills >= 31 || !internal_linux32_value(program, value->binary.left, TYPE_DOUBLE)) {
            return false;
        }
        internal_linux32_push_wide(program);
        if (!internal_linux32_value(program, value->binary.right, TYPE_DOUBLE)) {
            program->spills--;
            return false;
        }
        internal_instruction(program, ENCODER_ARM32_VFP, 7, 0);
        program->spills--;
    } else {
        const Function *cmp = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, "sf_cmp64");
        if (cmp == NULL || program->spills >= 31) {
            return false;
        }
        if (!internal_linux32_value(program, value->binary.left, TYPE_DOUBLE)) {
            return false;
        }
        internal_linux32_push_wide(program);
        if (!internal_linux32_value(program, value->binary.right, TYPE_DOUBLE)) {
            program->spills--;
            return false;
        }
        internal_linux32_push_wide(program);
        internal_call(program, internal_function_label(program, cmp));
        program->spills -= 2;
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    }
    switch (value->binary.operator) {
        case OP_EQUAL:
            internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_NOT_EQUAL);
            return true;
        case OP_NOT_EQUAL:
            internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
            return true;
        case OP_LESS:
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_NOT_EQUAL);
            return true;
        case OP_GREATER:
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_NOT_EQUAL);
            return true;
        case OP_LESS_EQUAL:
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
            internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_BELOW);
            return true;
        case OP_GREATER_EQUAL:
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
            internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_BELOW);
            return true;
        default:
            return false;
    }
}

bool internal_linux32_math_unary(InternalProgram *program, const InternalFunction *entry) {
    static const char MATH_REAL[] = "<rzc>/libraries/math/real/";
    const Function *function = entry->function;
    if (!function->is_library || program->runtime_libraries == NULL ||
        strncmp(function->source_path, MATH_REAL, sizeof MATH_REAL - 1) != 0) {
        return false;
    }
    const char *path = function->source_path + sizeof MATH_REAL - 1;
    if (program->cpu == TARGET_CPU_ARM32HF && strcmp(path, "sqrt.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_ARM32_VFP, 6, 0);
        return true;
    }
    const char *helper = NULL;
    if (strcmp(path, "sqrt.rz") == 0) {
        helper = "sf_sqrt64";
    } else if (strcmp(path, "floor/native-arm64/floor.rz") == 0) {
        helper = "sf_floor64";
    } else if (strcmp(path, "ceil.rz") == 0) {
        helper = "sf_ceil64";
    } else if (strcmp(path, "trunc.rz") == 0) {
        helper = "sf_trunc64";
    } else {
        return false;
    }
    const Function *target = find_function(program->runtime_libraries, helper);
    if (target == NULL) {
        return false;
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_JUMP, internal_function_label(program, target), 0);
    return true;
}
#endif
