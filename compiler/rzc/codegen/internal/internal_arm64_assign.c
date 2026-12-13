#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_assign(InternalProgram *program, const Expression *target, const Expression *value, Operator op) {
    if (target->kind == EXPRESSION_NAME) {
        return internal_arm64_store(program, target->name.symbol, value, op);
    }
    ValueType type = target->type;
    if (program->spills == 32 || !internal_arm64_value(program, value, type)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    bool addressed = internal_arm64_place(program, target);
    program->spills--;
    if (!addressed) {
        return false;
    }
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_ARM64_ADDRESS, ENCODER_RAX);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    const TypeInfo *info = type_info(type);
    if (op != OP_ASSIGN) {
        internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RCX, ENCODER_ARM64_ADDRESS,
                                   (uint32_t)info->size | (info->is_signed ? 16U : 0U));
        if (!internal_arm64_arithmetic(program, op, type)) {
            return false;
        }
    }
    internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RAX, ENCODER_ARM64_ADDRESS, (uint32_t)info->size);
    return true;
}
#endif
