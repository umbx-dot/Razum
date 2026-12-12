#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    ValueType type = symbol->type;
    const TypeInfo *info = type_info(type);
    if (value == NULL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    } else if (!internal_arm64_value(program, value, type)) {
        return false;
    }
    if (op != OP_ASSIGN) {
        internal_instruction_extra(program, ENCODER_ARM64_LOAD_STACK, ENCODER_RCX, (uint32_t)offset,
                                   (uint32_t)info->size | (info->is_signed ? 16 : 0));
        if (!internal_arm64_arithmetic(program, op, type)) {
            return false;
        }
    }
    internal_instruction_extra(program, ENCODER_ARM64_STORE_STACK, ENCODER_RAX, (uint32_t)offset, (uint32_t)info->size);
    return true;
}
#endif
