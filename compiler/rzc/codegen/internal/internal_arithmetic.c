#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#ifdef RAZUM_RISCV64_ENCODER
static bool riscv64_arithmetic(InternalProgram *program, Operator op, ValueType type) {
    Riscv64IntBinary operation;
    switch (op) {
        case OP_DIVIDE: operation = RISCV64_INT_DIVIDE; break;
        case OP_REMAINDER: operation = RISCV64_INT_REMAINDER; break;
        case OP_BIT_AND: operation = RISCV64_INT_AND; break;
        case OP_BIT_OR: operation = RISCV64_INT_OR; break;
        case OP_BIT_XOR: operation = RISCV64_INT_XOR; break;
        case OP_SHIFT_LEFT: operation = RISCV64_INT_SHIFT_LEFT; break;
        case OP_SHIFT_RIGHT: operation = RISCV64_INT_SHIFT_RIGHT; break;
        case OP_EQUAL: operation = RISCV64_INT_EQUAL; break;
        case OP_NOT_EQUAL: operation = RISCV64_INT_NOT_EQUAL; break;
        case OP_LESS: operation = RISCV64_INT_LESS; break;
        case OP_GREATER: operation = RISCV64_INT_GREATER; break;
        case OP_LESS_EQUAL: operation = RISCV64_INT_LESS_EQUAL; break;
        case OP_GREATER_EQUAL: operation = RISCV64_INT_GREATER_EQUAL; break;
        default: return false;
    }
    bool unsigned_integer = (is_integer(type) && !type_info(type)->is_signed) || type == TYPE_POINTER;
    uint32_t flags = (internal_riscv64_register64(type) ? 1U : 0U) | (unsigned_integer ? 2U : 0U);
    internal_instruction(program, ENCODER_RISCV64_INT_BINARY, operation, flags);
    return true;
}
#endif

bool internal_arithmetic(InternalProgram *program, Operator op, ValueType type) {
    bool wide = program->cpu == TARGET_CPU_RISCV64 && internal_riscv64_wide(type);
    switch (op) {
        case OP_ADD:
            internal_instruction(program, wide ? ENCODER_ADD_REG64 : ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        case OP_MULTIPLY:
            internal_instruction(program, wide ? ENCODER_MUL_REG64 : ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        case OP_SUBTRACT:
            internal_instruction(program, wide ? ENCODER_SUB_REG64 : ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, wide ? ENCODER_MOV_REG64 : ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        default:
#ifdef RAZUM_RISCV64_ENCODER
            if (program->cpu == TARGET_CPU_RISCV64) {
                return riscv64_arithmetic(program, op, type);
            }
#endif
#ifdef RAZUM_LINUX32_ENCODER
            if (linux32_cpu(program->cpu)) {
                return internal_linux32_arithmetic(program, op, type);
            }
#endif
            return false;
    }
}
#endif
