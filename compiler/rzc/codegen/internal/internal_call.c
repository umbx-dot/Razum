#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_call(InternalProgram *program, int label) {
    bool win64 = program->windows && program->cpu == TARGET_CPU_X64;
    if (win64) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, 40);
    }
    internal_instruction(program, ENCODER_CALL, label, 0);
    if (win64) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, 40);
    }
}
#endif
