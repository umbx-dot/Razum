#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_stdout(InternalProgram *program) {
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_LABEL, 0);
    if (program->cpu == TARGET_CPU_X64) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDI, 1);
    }
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_AGAIN, 0);
    if (program->cpu == TARGET_CPU_ARM64) {
        internal_instruction(program, ENCODER_LINUX_WRITE_STDOUT, 0, 0);
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    }
    internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, (uint32_t)-4);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_AGAIN, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_LESS_EQUAL);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RDX, ENCODER_RAX);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_AGAIN, ENCODER_NOT_EQUAL);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_DONE, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
