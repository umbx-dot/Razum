#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_call(InternalProgram *program, int label) {
    if (program->windows) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, 40);
    }
    internal_instruction(program, ENCODER_CALL, label, 0);
    if (program->windows) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, 40);
    }
}
#endif
