#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_array(InternalProgram *program, const Expression *value) {
    if (value == NULL) {
        return false;
    }
    if (value->type == TYPE_POINTER && value->shape == NULL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RDX, 0);
        return true;
    }
    if (value->kind == EXPRESSION_NEW) {
        return internal_arm64_allocate(program, value, true);
    }
    if (value->type != TYPE_ARRAY || internal_arm64_storage(value->shape, true) < 0) {
        return false;
    }
    if (value->kind == EXPRESSION_CALL) {
        if (value->call.shrinks_array) {
            return internal_arm64_shrink(program, value);
        }
        return value->call.is_slice ? internal_arm64_slice(program, value) : internal_arm64_call(program, value);
    }
    if (value->kind == EXPRESSION_CONDITIONAL) {
        int otherwise = internal_label(program);
        int done = internal_label(program);
        if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
            !internal_arm64_array(program, value->conditional.when_true)) {
            return false;
        }
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, otherwise, 0);
        if (!internal_arm64_array(program, value->conditional.when_false)) {
            return false;
        }
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    if (!internal_arm64_place(program, value)) {
        return false;
    }
    if (value->shape->count >= 0) {
        internal_arm64_immediate(program, ENCODER_RDX, (uint64_t)value->shape->count);
        return true;
    }
    if (value->kind == EXPRESSION_FIELD && managed_array(value->shape)) {
        internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RDX, ENCODER_RAX, (8U << 5) | 8U);
        internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RAX, ENCODER_RAX, 8);
        return true;
    }
    if (value->kind != EXPRESSION_NAME || value->name.symbol->length_label == NULL) {
        return false;
    }
    int offset = internal_local(program, value->name.symbol);
    if (offset < 0) {
        return false;
    }
    internal_arm64_stack(program, true, ENCODER_RDX, offset + 8, 8, false);
    if (value->name.moves_owner) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_arm64_stack(program, false, ENCODER_RCX, offset, 8, false);
        internal_arm64_stack(program, false, ENCODER_RCX, offset + 8, 8, false);
    }
    return true;
}
#endif
