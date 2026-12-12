#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
void internal_arm64_narrow(InternalProgram *program, ValueType type) {
    const TypeInfo *info = type_info(type);
    if (type == TYPE_BOOL) {
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, ENCODER_NOT_EQUAL);
    } else if (info->size < 8) {
        internal_instruction_extra(program, ENCODER_ARM64_EXTEND, ENCODER_RAX, (uint32_t)info->size,
                                   info->is_signed ? ARM64_SIGNED : 0);
    }
}
#endif
