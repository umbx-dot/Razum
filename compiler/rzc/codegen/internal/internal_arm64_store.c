#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    ValueType type = symbol->type;
    if (!internal_arm64_scalar(type) || is_floating(type)) {
        return !symbol->is_reference && op == OP_ASSIGN && internal_arm64_initialize(program, symbol->shape, offset, value);
    }
    const TypeInfo *info = type_info(type);
    if (value == NULL) {
        if (type == TYPE_STRING) {
            int empty = internal_arm64_string(program, "", 0);
            if (empty < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)empty);
        } else {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        }
    } else if (!internal_arm64_value(program, value, type)) {
        return false;
    }
    if (op != OP_ASSIGN) {
        internal_arm64_stack(program, true, ENCODER_RCX, offset, (unsigned)info->size, info->is_signed);
        if (!internal_arm64_arithmetic(program, op, type)) {
            return false;
        }
    }
    internal_arm64_stack(program, false, ENCODER_RAX, offset, (unsigned)info->size, false);
    return true;
}
#endif
