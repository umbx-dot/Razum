#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_arithmetic(InternalProgram *program, Operator op, ValueType type) {
    switch (op) {
        case OP_BIT_AND:
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
            return true;
        case OP_BIT_OR:
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
            return true;
        case OP_BIT_XOR:
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
            return true;
        case OP_SHIFT_LEFT:
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SHL, 0);
            return true;
        case OP_SHIFT_RIGHT: {
            bool is_signed = is_integer(type) && type_info(type)->is_signed;
            internal_instruction(program, ENCODER_LINUX_BINARY, is_signed ? LINUX32_SAR : LINUX32_SHR, 0);
            return true;
        }
        case OP_DIVIDE:
        case OP_REMAINDER: {
            bool is_signed = is_integer(type) && type_info(type)->is_signed;
            if (!program->divide_fault_label) {
                program->divide_fault_label = internal_label(program);
            }
            if (!program->linux32_udiv_label) {
                program->linux32_udiv_label = internal_label(program);
            }
            if (is_signed && !program->linux32_sdiv_label) {
                program->linux32_sdiv_label = internal_label(program);
            }
            internal_call(program, is_signed ? program->linux32_sdiv_label : program->linux32_udiv_label);
            if (op == OP_REMAINDER) {
                internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            }
            return true;
        }
        default:
            return false;
    }
}
#endif
