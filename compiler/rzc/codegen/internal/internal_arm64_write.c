#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_write(InternalProgram *program) {
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_call(program, ENCODER_WRITE_LABEL);
    program->writes = true;
}
#endif
