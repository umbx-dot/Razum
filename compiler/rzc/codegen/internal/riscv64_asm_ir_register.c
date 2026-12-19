#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
int riscv64_asm_ir_register(unsigned number) {
    switch (number) {
    case 0: return ENCODER_RISCV64_ZERO;
    case 1: return ENCODER_LINK_REGISTER;
    case 2: return ENCODER_RSP;
    case 5: return ENCODER_RCX;
    case 6: return ENCODER_RISCV64_RESULT;
    case 7: return ENCODER_RISCV64_CALLEE;
    case 9: return ENCODER_RISCV64_ENTRY;
    case 10: return ENCODER_RAX;
    case 11: return ENCODER_RSI;
    case 12: return ENCODER_RDX;
    case 13: return ENCODER_RDI;
    case 14: return ENCODER_R8;
    case 15: return ENCODER_R9;
    case 16: return ENCODER_RISCV64_FIRST_ARGUMENT + 6;
    case 17: return ENCODER_RISCV64_SYSCALL_NUMBER;
    case 30: return ENCODER_RISCV64_ADDRESS;
    }
    return -1;
}
#endif
