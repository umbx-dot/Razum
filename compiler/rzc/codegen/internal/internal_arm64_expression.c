#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "checking/checking.h"

bool internal_arm64_expression(InternalProgram *program, const Expression *value) {
    if (!internal_arm64_scalar(value->type)) {
        return false;
    }
    const Expression *folded = fold_constant(value);
    if (folded != NULL && folded->kind == EXPRESSION_INT) {
        uint64_t bits = (uint64_t)folded->int_literal.value;
        if (bits <= UINT32_MAX) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)bits);
        } else {
            internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RAX, (uint32_t)bits, (uint32_t)(bits >> 32));
        }
        return true;
    }
    switch (value->kind) {
        case EXPRESSION_NAME: {
            int offset = internal_local(program, value->name.symbol);
            if (offset < 0) {
                return false;
            }
            const TypeInfo *info = type_info(value->type);
            internal_instruction_extra(program, ENCODER_ARM64_LOAD_STACK, ENCODER_RAX, (uint32_t)offset,
                                       (uint32_t)info->size | (info->is_signed ? 16 : 0));
            return true;
        }
        case EXPRESSION_CALL:
            return internal_arm64_call(program, value);
        case EXPRESSION_CAST:
            return internal_arm64_value(program, value->cast.operand, value->type);
        case EXPRESSION_BINARY:
            return internal_arm64_binary(program, value);
        case EXPRESSION_UNARY:
            if (!internal_arm64_expression(program, value->unary.operand)) {
                return false;
            }
            if (value->unary.operator == OP_NOT) {
                internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, ENCODER_EQUAL);
            } else {
                internal_instruction(program, value->unary.operator == OP_NEGATE ? ENCODER_ARM64_NEGATE : ENCODER_ARM64_NOT, 0, 0);
                internal_arm64_narrow(program, value->type);
            }
            return true;
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_arm64_value(program, value->conditional.when_true, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_arm64_value(program, value->conditional.when_false, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        default:
            return false;
    }
}
#endif
