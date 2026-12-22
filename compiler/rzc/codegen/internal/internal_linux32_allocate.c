#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_allocate(InternalProgram *program, const Expression *value, bool array) {
    const Expression *count = value->allocation.count;
    if (value->allocation.element->kind != TYPE_INT || !value->allocation.checked ||
        (array && count == NULL) || (count != NULL && count->type != TYPE_INT)) {
        return false;
    }
    if (count != NULL) {
        if (!internal_expression(program, count)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (INT32_MAX - 8) / 4);
        internal_linux32_bounds(program, ENCODER_BELOW);
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    }
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    if (!program->allocate_array_label) {
        program->allocate_array_label = internal_label(program);
    }
    internal_call(program, program->allocate_array_label);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    return true;
}
#endif
