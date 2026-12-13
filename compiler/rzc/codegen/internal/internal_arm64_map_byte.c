#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_map_byte(InternalProgram *program, uint32_t offset, unsigned byte, int mismatch) {
    int base = ENCODER_ARM64_ADDRESS;
    if (offset > 4095) {
        base = ENCODER_ARM64_SCRATCH;
        internal_arm64_immediate(program, base, offset);
        internal_instruction(program, ENCODER_ADD_REG64, base, ENCODER_ARM64_ADDRESS);
        offset = 0;
    }
    internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RAX, base, (offset << 5) | 1);
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, byte);
    internal_instruction(program, ENCODER_JUMP_IF, mismatch, ENCODER_NOT_EQUAL);
}
#endif
