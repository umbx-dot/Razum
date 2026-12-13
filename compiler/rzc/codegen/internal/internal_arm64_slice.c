#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_slice(InternalProgram *program, const Expression *value) {
    const Expression *base = LIST_AT(value->call.arguments, Expression, 0);
    const Expression *start = LIST_AT(value->call.arguments, Expression, 1);
    const Expression *count = LIST_AT(value->call.arguments, Expression, 2);
    int size = internal_arm64_storage(value->shape->element, false);
    if (size <= 0 || program->spills > 30 || !internal_arm64_expression(program, start)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    int spills = program->spills++;
    bool supported = internal_arm64_expression(program, count);
    if (supported) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        supported = internal_arm64_array(program, base);
    }
    program->spills = spills;
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_POP, ENCODER_ARM64_ADDRESS, 0);
    internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    internal_arm64_bounds(program, ENCODER_RCX, ENCODER_RDX, ENCODER_ABOVE);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RDX, ENCODER_RCX);
    internal_arm64_bounds(program, ENCODER_ARM64_ADDRESS, ENCODER_RDX, ENCODER_ABOVE);
    internal_instruction(program, ENCODER_ARM64_SCALED_ADD, 0, (uint32_t)size);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_ARM64_ADDRESS);
    return true;
}
#endif
