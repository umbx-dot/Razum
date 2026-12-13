#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_allocate(InternalProgram *program, const Expression *value, bool array) {
    int size = internal_arm64_storage(value->allocation.element, false);
    const Expression *count = value->allocation.count;
    bool checked = value->allocation.checked;
    if (size <= 0 || (array && (!checked || count == NULL || program->spills == 32)) ||
        (count != NULL && !internal_arm64_expression(program, count))) {
        return false;
    }
    int invalid = -1;
    if (count == NULL) {
        internal_arm64_immediate(program, ENCODER_RAX, 1);
    } else {
        uint64_t limit = array ? INT32_MAX : (uint64_t)(INT64_MAX - 16) / (unsigned)size;
        internal_arm64_immediate(program, ENCODER_RCX, limit);
        if (checked) {
            internal_arm64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_ABOVE);
        } else {
            invalid = internal_label(program);
            internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
            internal_instruction(program, ENCODER_JUMP_IF, invalid, ENCODER_ABOVE);
        }
    }
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    }
    if (size != 1) {
        internal_arm64_immediate(program, ENCODER_RCX, (uint64_t)size);
        internal_instruction(program, ENCODER_ARM64_INTEGER_BINARY, ARM64_MULTIPLY, ARM64_WIDE);
    }
    if (program->allocate_array_label == 0) {
        program->allocate_array_label = internal_label(program);
    }
    internal_call(program, program->allocate_array_label);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RDX, 0);
    }
    if (checked) {
        internal_arm64_immediate(program, ENCODER_RCX, 0);
        internal_arm64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_EQUAL);
    }
    if (invalid >= 0) {
        int done = internal_label(program);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, invalid, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LABEL, done, 0);
    }
    return true;
}
#endif
