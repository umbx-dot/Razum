#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_allocate(InternalProgram *program, const Expression *value, bool array) {
    const Expression *count = value->allocation.count;
    bool checked = value->allocation.checked;
    int width = internal_linux32_storage(value->allocation.element);
    if (width <= 0 || (array && (!checked || count == NULL || owned_record(value->allocation.element))) ||
        (count != NULL && !is_integer(count->type))) {
        return false;
    }
    int invalid = -1;
    int hi_bad = -1;
    if (count != NULL) {
        if (!internal_linux32_expression(program, count)) {
            return false;
        }
        if (internal_linux32_wide(count->type)) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
            if (checked) {
                if (program->bounds_fault_label == 0) {
                    program->bounds_fault_label = internal_label(program);
                }
                internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, ENCODER_NOT_EQUAL);
            } else {
                hi_bad = internal_label(program);
                internal_instruction(program, ENCODER_JUMP_IF, hi_bad, ENCODER_NOT_EQUAL);
            }
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)((INT32_MAX - 8) / width));
        if (checked) {
            internal_linux32_bounds(program, ENCODER_BELOW);
        } else {
            invalid = internal_label(program);
            internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
            internal_instruction(program, ENCODER_JUMP_IF, invalid, ENCODER_BELOW);
        }
    } else {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    }
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    }
    if (width != 1) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)width);
        internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    if (!program->allocate_array_label) {
        program->allocate_array_label = internal_label(program);
    }
    internal_call(program, program->allocate_array_label);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    if (invalid >= 0) {
        int done = internal_label(program);
        internal_instruction(program, ENCODER_JUMP, done, 0);
        if (hi_bad >= 0) {
            internal_instruction(program, ENCODER_LABEL, hi_bad, 0);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        }
        internal_instruction(program, ENCODER_LABEL, invalid, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LABEL, done, 0);
    }
    return true;
}
#endif
