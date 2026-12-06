#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_pair(InternalProgram *program, const Expression *left, const Expression *right) {
    if (program->spills == 32 || !internal_expression(program, left)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    bool supported = internal_expression(program, right);
    program->spills--;
    if (supported) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    return supported;
}
#endif
