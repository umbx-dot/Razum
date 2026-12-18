#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_slice(InternalProgram *program, const Expression *value) {
    bool shrink = value->call.shrinks_array;
    const Expression *base = LIST_AT(value->call.arguments, Expression, 0);
    const Expression *count = LIST_AT(value->call.arguments, Expression, shrink ? 1 : 2);
    int width = internal_riscv64_array_width(value->shape);
    int spills = program->spills;
    if (width == 0 || spills > (shrink ? 31 : 30)) {
        return false;
    }
    if (!shrink) {
        const Expression *start = LIST_AT(value->call.arguments, Expression, 1);
        if (!internal_riscv64_value(program, start, TYPE_LONG)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    if (!internal_riscv64_value(program, count, TYPE_LONG)) {
        program->spills = spills;
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    bool supported = internal_riscv64_array(program, base);
    program->spills = spills;
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RDX, 0);
    if (!shrink) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_riscv64_bounds(program, ENCODER_RCX, ENCODER_RISCV64_LENGTH, ENCODER_ABOVE);
        internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RISCV64_LENGTH, ENCODER_RCX);
    }
    internal_riscv64_bounds(program, ENCODER_RDX, ENCODER_RISCV64_LENGTH, ENCODER_ABOVE);
    if (!shrink) {
        internal_instruction(program, ENCODER_RISCV64_SCALE_INDEX, ENCODER_RCX, width == 8 ? 3 : 2);
        internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RISCV64_LENGTH, ENCODER_RDX);
    return true;
}
#endif
