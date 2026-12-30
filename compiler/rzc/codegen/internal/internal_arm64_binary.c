#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_binary(InternalProgram *program, const Expression *value) {
    Operator op = value->binary.operator;
    if (op == OP_AND || op == OP_OR) {
        if (!internal_arm64_value(program, value->binary.left, TYPE_BOOL)) {
            return false;
        }
        int done = internal_label(program);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, op == OP_AND ? ENCODER_EQUAL : ENCODER_NOT_EQUAL);
        if (!internal_arm64_value(program, value->binary.right, TYPE_BOOL)) {
            return false;
        }
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    ValueType type = value->binary.operation;
    const Expression *right = value->binary.right;
    if (program->optimize && right->kind == EXPRESSION_INT && internal_condition(op) < 0) {
        int64_t rval = right->int_literal.value;
        const TypeInfo *info = type_info(type);
        int max_shift = info->size == 8 ? 63 : 31;
        bool is_identity = ((op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR ||
                             op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) && rval == 0) ||
                           ((op == OP_MULTIPLY || op == OP_DIVIDE) && rval == 1);
        if (is_identity) {
            if (!internal_arm64_value(program, value->binary.left, type)) {
                return false;
            }
            internal_arm64_narrow(program, type);
            return true;
        }
        if (rval > 1 && ((uint64_t)rval & ((uint64_t)rval - 1u)) == 0u) {
            int shift = 0;
            uint64_t tmp = (uint64_t)rval;
            while (tmp > 1u) {
                tmp >>= 1;
                shift++;
            }
            if (shift >= 1 && shift <= max_shift) {
                Operator alt = op;
                uint64_t imm = (uint64_t)shift;
                if (op == OP_MULTIPLY) {
                    alt = OP_SHIFT_LEFT;
                } else if (op == OP_DIVIDE && !info->is_signed) {
                    alt = OP_SHIFT_RIGHT;
                } else if (op == OP_REMAINDER && !info->is_signed) {
                    alt = OP_BIT_AND;
                    imm = (uint64_t)rval - 1u;
                }
                if (alt != op) {
                    if (!internal_arm64_value(program, value->binary.left, type)) {
                        return false;
                    }
                    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
                    internal_arm64_immediate(program, ENCODER_RAX, imm);
                    return internal_arm64_arithmetic(program, alt, type);
                }
            }
        }
    }
    bool direct = program->optimize && (right->kind == EXPRESSION_INT || right->kind == EXPRESSION_NAME);
    if ((!direct && program->spills == 32) || !internal_arm64_value(program, value->binary.left, type)) {
        return false;
    }
    if (direct) {
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
        if (!internal_arm64_value(program, right, type)) {
            return false;
        }
    } else {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool supported = internal_arm64_value(program, right, type);
        program->spills--;
        if (!supported) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    int condition = internal_condition(op);
    if (condition < 0) {
        return internal_arm64_arithmetic(program, op, type);
    }
    if (!type_info(type)->is_signed) {
        switch (condition) {
            case ENCODER_LESS: condition = ENCODER_BELOW; break;
            case ENCODER_LESS_EQUAL: condition = ENCODER_BELOW_EQUAL; break;
            case ENCODER_GREATER: condition = ENCODER_ABOVE; break;
            case ENCODER_GREATER_EQUAL: condition = ENCODER_ABOVE_EQUAL; break;
        }
    }
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, (uint32_t)condition);
    return true;
}
#endif
