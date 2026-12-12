#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_arithmetic(InternalProgram *program, Operator op, ValueType type) {
    int operation;
    switch (op) {
        case OP_ADD: operation = ARM64_ADD; break;
        case OP_SUBTRACT: operation = ARM64_SUBTRACT; break;
        case OP_MULTIPLY: operation = ARM64_MULTIPLY; break;
        case OP_BIT_AND: operation = ARM64_AND; break;
        case OP_BIT_OR: operation = ARM64_OR; break;
        case OP_BIT_XOR: operation = ARM64_XOR; break;
        case OP_SHIFT_LEFT: operation = ARM64_SHIFT_LEFT; break;
        case OP_SHIFT_RIGHT: operation = ARM64_SHIFT_RIGHT; break;
        case OP_DIVIDE: operation = ARM64_DIVIDE; break;
        case OP_REMAINDER: operation = ARM64_REMAINDER; break;
        default: return false;
    }
    const TypeInfo *info = type_info(type);
    uint32_t flags = (info->size == 8 ? ARM64_WIDE : 0) | (info->is_signed ? ARM64_SIGNED : 0);
    uint32_t fault = 0;
    if (op == OP_DIVIDE || op == OP_REMAINDER) {
        if (program->divide_fault_label == 0) {
            program->divide_fault_label = internal_label(program);
        }
        fault = (uint32_t)program->divide_fault_label;
    }
    internal_instruction_extra(program, ENCODER_ARM64_INTEGER_BINARY, operation, flags, fault);
    internal_arm64_narrow(program, type);
    return true;
}
#endif
