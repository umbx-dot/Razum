#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset) {
    int size = internal_riscv64_storage(value->shape);
    if (size <= 0 || size > ENCODER_RISCV64_FRAME_MAX - 15) {
        return false;
    }
    int scratch = (size + 15) & ~15;
    if (scratch > ENCODER_RISCV64_FRAME_MAX - program->frame - program->riscv64_temporary) {
        return false;
    }
    internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)scratch);
    program->riscv64_temporary += scratch;
    bool called = internal_riscv64_call_into(program, value, 0, false);
    program->riscv64_temporary -= scratch;
    if (!called) {
        return false;
    }
    if (target == NULL) {
        internal_riscv64_record_owners(program, value->shape->structure, 0, false);
    } else {
        int destination = offset + scratch;
        internal_riscv64_record_owners(program, target->shape->structure, destination, false);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)destination);
        internal_riscv64_copy(program, size, (destination & 7) == 0 && shape_alignment(target->shape) >= 8);
    }
    internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)scratch);
    return true;
}
#endif
