#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_allocate(InternalProgram *program, const Expression *value, bool array) {
    int size = internal_riscv64_storage(value->allocation.element);
    const Expression *count = value->allocation.count;
    bool checked = value->allocation.checked;
    if (size <= 0 || pointer_mode(value->allocation.element) != POINTER_RAW ||
        owned_record(value->allocation.element) ||
        (array && (!checked || count == NULL || program->spills == 32)) ||
        (count != NULL && !internal_riscv64_value(program, count, TYPE_LONG))) {
        return false;
    }
    int invalid = -1;
    if (count == NULL) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    } else {
        uint64_t limit = array ? INT32_MAX : (uint64_t)(INT64_MAX - 16) / (unsigned)size;
        if (limit == (uint64_t)(int32_t)limit) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)limit);
        } else {
            internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RCX, (uint32_t)limit, (uint32_t)(limit >> 32));
        }
        if (checked) {
            internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_ABOVE);
        } else {
            invalid = internal_label(program);
            internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
            internal_instruction(program, ENCODER_JUMP_IF, invalid, ENCODER_ABOVE);
        }
    }
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    }
    internal_riscv64_scale(program, ENCODER_RAX, size);
    if (program->allocate_array_label == 0) {
        program->allocate_array_label = internal_label(program);
    }
    internal_call(program, program->allocate_array_label);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_LENGTH, 0);
    }
    if (checked) {
        internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RISCV64_ZERO, ENCODER_EQUAL);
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
