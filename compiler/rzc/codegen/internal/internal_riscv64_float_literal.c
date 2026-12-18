#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

void internal_riscv64_float_literal(InternalProgram *program, int reg, double value, bool single) {
    int source = ENCODER_RISCV64_ZERO;
    if (single) {
        float narrow = (float)value;
        uint32_t bits;
        memcpy(&bits, &narrow, sizeof bits);
        if (bits != 0) {
            source = ENCODER_RAX;
            internal_instruction(program, ENCODER_MOV_IMM, source, bits);
        }
        internal_riscv64_float_op(program, RISCV64_FP_BITS_TO_SINGLE, reg, source, ENCODER_RISCV64_ZERO);
        return;
    }
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    if (bits != 0) {
        source = ENCODER_RAX;
        internal_instruction_extra(program, ENCODER_MOV_LITERAL, source, (uint32_t)bits, (uint32_t)(bits >> 32));
    }
    internal_riscv64_float_op(program, RISCV64_FP_BITS_TO_DOUBLE, reg, source, ENCODER_RISCV64_ZERO);
}
#endif
