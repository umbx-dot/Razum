#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_assign(InternalProgram *program, const Expression *target, const Expression *value, Operator op, bool replaces) {
    if (is_floating(target->type)) {
        return internal_arm64_float_assign(program, target, value, op);
    }
    if (is_aggregate(target->type)) {
        int size = internal_arm64_storage(target->shape, false);
        bool moves = owned_record(target->shape);
        if (size < 0 || op != OP_ASSIGN || managed_array(target->shape) || program->spills == 32 ||
            (moves && target->kind != EXPRESSION_NAME)) {
            return false;
        }
        if (moves) {
            if (value->kind == EXPRESSION_NAME && value->name.symbol == target->name.symbol) {
                return true;
            }
            int offset = internal_local(program, target->name.symbol);
            if (offset < 0) {
                return false;
            }
            if (replaces) {
                if (value->kind == EXPRESSION_CALL) {
                    return internal_arm64_record_call(program, value, target->name.symbol, offset);
                }
                internal_arm64_record_owners(program, target->shape->structure, offset, false);
            }
            return internal_arm64_initialize(program, target->shape, offset, value);
        }
        if (!internal_arm64_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool addressed = internal_arm64_place(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_arm64_copy(program, size);
        return true;
    }
    if (target->kind == EXPRESSION_NAME && target->name.symbol->kind != SYMBOL_GLOBAL) {
        if (replaces) {
            return target->type == TYPE_POINTER && internal_arm64_replace_pointer(program, target->name.symbol, value);
        }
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
