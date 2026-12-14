#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "checking/checking.h"

bool internal_arm64_expression(InternalProgram *program, const Expression *value) {
    if (!internal_arm64_scalar(value->type) || is_floating(value->type)) {
        return false;
    }
    const Expression *folded = fold_constant(value, program->cpu);
    if (folded != NULL && folded->kind == EXPRESSION_INT) {
        internal_arm64_immediate(program, ENCODER_RAX, (uint64_t)folded->int_literal.value);
        return true;
    }
    switch (value->kind) {
        case EXPRESSION_INT:
            internal_arm64_immediate(program, ENCODER_RAX, (uint64_t)value->int_literal.value);
            return true;
        case EXPRESSION_STRING: {
            int offset = internal_arm64_string(program, value->string.bytes, value->string.length);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        case EXPRESSION_NAME: {
            const TypeInfo *info = type_info(value->type);
            if (value->name.symbol->kind == SYMBOL_GLOBAL) {
                if (!internal_arm64_global(program, value->name.symbol)) {
                    return false;
                }
                internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RAX, ENCODER_RAX,
                                           (uint32_t)info->size | (info->is_signed ? 16U : 0U));
                return true;
            }
            int offset = internal_local(program, value->name.symbol);
            if (offset < 0) {
                return false;
            }
            internal_arm64_stack(program, true, ENCODER_RAX, offset, (unsigned)info->size, info->is_signed);
            if (value->name.moves_owner) {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                internal_arm64_stack(program, false, ENCODER_RCX, offset, 8, false);
            }
            return true;
        }
        case EXPRESSION_NEW:
            return internal_arm64_allocate(program, value, false);
        case EXPRESSION_ADDRESS:
            return internal_arm64_place(program, value->unary.operand);
        case EXPRESSION_FUNCTION:
            if (value->function_value->body == NULL || value->function_value->extern_dll != NULL) {
                return false;
            }
            internal_instruction(program, ENCODER_ARM64_CODE_ADDRESS, ENCODER_RAX,
                                 (uint32_t)internal_function_label(program, value->function_value));
            return true;
        case EXPRESSION_FIELD:
        case EXPRESSION_DEREF:
        case EXPRESSION_INDEX: {
            if (value->kind == EXPRESSION_FIELD && value->field.is_length) {
                if (value->field.base->shape->count >= 0) {
                    internal_arm64_immediate(program, ENCODER_RAX, (uint64_t)value->field.base->shape->count);
                    return true;
                }
                if (!internal_arm64_array(program, value->field.base)) {
                    return false;
                }
                internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RAX, ENCODER_RDX);
                return true;
            }
            if (!internal_arm64_place(program, value)) {
                return false;
            }
            const TypeInfo *info = type_info(value->type);
            internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_RAX, ENCODER_RAX,
                                       (uint32_t)info->size | (info->is_signed ? 16U : 0U));
            return true;
        }
        case EXPRESSION_CALL:
            if (value->call.map_keys != NULL) {
                return internal_arm64_map(program, value);
            }
            return internal_arm64_call(program, value);
        case EXPRESSION_CAST:
            return internal_arm64_value(program, value->cast.operand, value->type);
        case EXPRESSION_BINARY:
            return is_floating(value->binary.operation) ? internal_arm64_float_binary(program, value) :
                   internal_arm64_binary(program, value);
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
