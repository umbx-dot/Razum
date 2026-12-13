#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_shrink(InternalProgram *program, const Expression *value) {
    const Expression *array = LIST_AT(value->call.arguments, Expression, 0);
    const Expression *length = LIST_AT(value->call.arguments, Expression, 1);
    if (program->spills == 32 || !internal_arm64_expression(program, length)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    bool supported = internal_arm64_array(program, array);
    program->spills--;
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    internal_arm64_bounds(program, ENCODER_RCX, ENCODER_RDX, ENCODER_ABOVE);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RCX);
    return true;
}
#endif
