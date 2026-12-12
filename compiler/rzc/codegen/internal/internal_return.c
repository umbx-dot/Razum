#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_return(InternalProgram *program, int tail_label) {
    if (program->frame != 0) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)program->frame);
    }
    if (program->cpu == TARGET_CPU_ARM64) {
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
    }
    internal_instruction(program, tail_label < 0 ? ENCODER_RET : ENCODER_JUMP, tail_label < 0 ? 0 : tail_label, 0);
}
#endif
