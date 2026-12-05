#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_arithmetic(InternalProgram *program, Operator op) {
    switch (op) {
        case OP_ADD:
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        case OP_MULTIPLY:
            internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        case OP_SUBTRACT:
            internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            return true;
        default:
            return false;
    }
}
#endif
