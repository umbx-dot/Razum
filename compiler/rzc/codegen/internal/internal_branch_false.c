#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_branch_false(InternalProgram *program, const Expression *value, int label) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        if (!internal_arm64_expression(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
        return true;
    }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        if (value->kind == EXPRESSION_UNARY && value->unary.operator == OP_NOT) {
            int ok = internal_label(program);
            if (!internal_branch_false(program, value->unary.operand, ok)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, label, 0);
            internal_instruction(program, ENCODER_LABEL, ok, 0);
            return true;
        }
        if (value->kind == EXPRESSION_BINARY && value->binary.operator == OP_AND) {
            return internal_branch_false(program, value->binary.left, label) &&
                   internal_branch_false(program, value->binary.right, label);
        }
        if (value->kind == EXPRESSION_BINARY && value->binary.operator == OP_OR) {
            int try_right = internal_label(program);
            int ok = internal_label(program);
            if (!internal_branch_false(program, value->binary.left, try_right)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, ok, 0);
            internal_instruction(program, ENCODER_LABEL, try_right, 0);
            if (!internal_branch_false(program, value->binary.right, label)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, ok, 0);
            return true;
        }
        if (value->kind == EXPRESSION_BINARY) {
            int condition = internal_condition(value->binary.operator);
            if (condition >= 0) {
                ValueType type = value->binary.operation;
                if (is_floating(type)) {
                    return internal_linux32_float_compare(program, value, label);
                }
                if (type == TYPE_STRING || !internal_linux32_scalar(type)) {
                    return false;
                }
                if (internal_linux32_wide(type)) {
                    return internal_linux32_wide_compare(program, value, label);
                }
                if ((value->binary.operator == OP_EQUAL || value->binary.operator == OP_NOT_EQUAL) &&
                    value->binary.left->type == TYPE_BOOL && value->binary.right->type == TYPE_BOOL) {
                    type = TYPE_BOOL;
                }
                if (!internal_pair(program, value->binary.left, value->binary.right, type)) {
                    return false;
                }
                bool unsigned_integer = type == TYPE_POINTER || type == TYPE_FUNCTION || type == TYPE_BOOL ||
                                        (is_integer(type) && !type_info(type)->is_signed);
                if (unsigned_integer) {
                    switch (condition) {
                        case ENCODER_LESS: condition = ENCODER_BELOW; break;
                        case ENCODER_GREATER_EQUAL: condition = ENCODER_ABOVE_EQUAL; break;
                        case ENCODER_LESS_EQUAL: condition = ENCODER_BELOW_EQUAL; break;
                        case ENCODER_GREATER: condition = ENCODER_ABOVE; break;
                    }
                }
                internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, unsigned_integer ? 1U : 0U);
                internal_instruction(program, ENCODER_JUMP_IF, label, (uint32_t)condition ^ 1);
                return true;
            }
        }
        if (is_floating(value->type)) {
            if (!internal_linux32_value(program, value, TYPE_BOOL)) {
                return false;
            }
            internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
            return true;
        }
        if (!internal_linux32_scalar(value->type) || !internal_linux32_expression(program, value)) {
            return false;
        }
        if (internal_linux32_wide(value->type)) {
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
        }
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
        return true;
    }
#endif
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    ValueType type = value->kind == EXPRESSION_BINARY ? value->binary.operation : TYPE_VOID;
    bool wide = riscv64 && internal_riscv64_wide(type);
    bool unsigned_integer = riscv64 && (type == TYPE_UINT || type == TYPE_ULONG);
    if (type == TYPE_INT || wide || unsigned_integer) {
        int condition = internal_condition(value->binary.operator);
        if (condition >= 0) {
            if (!internal_pair(program, value->binary.left, value->binary.right, type)) {
                return false;
            }
            if (unsigned_integer) {
                switch (condition) {
                    case ENCODER_LESS: condition = ENCODER_BELOW; break;
                    case ENCODER_GREATER_EQUAL: condition = ENCODER_ABOVE_EQUAL; break;
                    case ENCODER_LESS_EQUAL: condition = ENCODER_BELOW_EQUAL; break;
                    case ENCODER_GREATER: condition = ENCODER_ABOVE; break;
                }
            }
            internal_instruction(program, wide ? ENCODER_CMP_REG64 : ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_JUMP_IF, label, (uint32_t)condition ^ 1);
            return true;
        }
    }
    if (!(riscv64 ? internal_riscv64_scalar(value->type) : value->type == TYPE_INT || value->type == TYPE_BOOL) ||
        !internal_expression(program, value)) {
        return false;
    }
    internal_instruction(program, riscv64 ? ENCODER_TEST_REG64 : ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, label, ENCODER_EQUAL);
    return true;
}
#endif
