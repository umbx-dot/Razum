#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_write_error(InternalProgram *program, int label) {
    int done = internal_label(program);
    if (program->riscv64_text_length_label == 0) {
        program->riscv64_text_length_label = internal_label(program);
    }
    internal_instruction(program, ENCODER_LABEL, label, 0);
    internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_CALL, program->riscv64_text_length_label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RAX);
    if (program->arm64_sync_output) {
        internal_riscv64_output_lock(program, true, true);
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 2);
    internal_call(program, ENCODER_WRITE_AGAIN);
    if (program->arm64_sync_output) {
        internal_riscv64_output_lock(program, false, false);
    }
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
    program->writes = true;
}
#endif
