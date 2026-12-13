#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset) {
    int size = internal_arm64_storage(value->shape, false);
    if (size <= 0 || size > ENCODER_ARM64_FRAME_MAX - 15) {
        return false;
    }
    int scratch = (size + 15) & ~15;
    if (scratch > ENCODER_ARM64_FRAME_MAX - program->frame - program->arm64_temporary) {
        return false;
    }
    internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)scratch);
    program->arm64_temporary += scratch;
    bool called = internal_arm64_call_into(program, value, 0, false);
    program->arm64_temporary -= scratch;
    if (!called) {
        return false;
    }
    if (target == NULL) {
        internal_arm64_record_owners(program, value->shape->structure, 0, false);
    } else {
        int destination = offset + scratch;
        internal_arm64_record_owners(program, target->shape->structure, destination, false);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)destination);
        internal_arm64_copy(program, size);
    }
    internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)scratch);
    return true;
}
#endif
