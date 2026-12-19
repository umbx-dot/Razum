#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_map_byte(InternalProgram *program, uint32_t offset, unsigned byte, int mismatch) {
    int address = ENCODER_RDX;
    if (offset != 0) {
        address = ENCODER_RCX;
        if (offset <= 2047) {
            internal_instruction(program, ENCODER_MOV_REG64, address, ENCODER_RDX);
            internal_instruction(program, ENCODER_RISCV64_ADD_IMM, address, offset);
        } else {
            internal_instruction(program, ENCODER_MOV_IMM, address, offset);
            internal_instruction(program, ENCODER_ADD_REG64, address, ENCODER_RDX);
        }
    }
    internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RAX, (uint32_t)address, 2);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, byte);
    internal_instruction(program, ENCODER_JUMP_IF, mismatch, ENCODER_NOT_EQUAL);
}
#endif
