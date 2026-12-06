#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool generated_bswap(InternalProgram *program, GeneratedOperand operand) {
    if (operand.kind != GENERATED_REGISTER) {
        return false;
    }
    if (operand.width == 2 && operand.reg < 4) {
        uint32_t bytes = 0x86 | ((uint32_t)(0xc4 + 9 * operand.reg) << 8);
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, bytes, 0);
        return true;
    }
    if (operand.width != 4 && operand.width != 8) {
        return false;
    }
    int rex = ((operand.width == 8) << 3) | (operand.reg >> 3);
    if (rex != 0) {
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, (uint32_t)(0x40 | rex), 0);
    }
    uint32_t bytes = 0x0f | ((uint32_t)(0xc8 | (operand.reg & 7)) << 8);
    internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, bytes, 0);
    return true;
}

bool generated_movbe(InternalProgram *program, GeneratedOperand left, GeneratedOperand right) {
    bool store = left.kind == GENERATED_MEMORY;
    GeneratedOperand reg = store ? right : left;
    GeneratedOperand memory = store ? left : right;
    if (reg.kind != GENERATED_REGISTER || memory.kind != GENERATED_MEMORY || reg.width < 2 ||
        (memory.width != 0 && memory.width != reg.width)) {
        return false;
    }
    int opcode = store ? 0xf1 : 0xf0;
    if (reg.width == 2) {
        opcode |= 3 << 9;
    }
    memory.width = reg.width;
    generated_modrm_sse_map(program, opcode, reg.reg, memory, 2, -1);
    return true;
}
#endif
