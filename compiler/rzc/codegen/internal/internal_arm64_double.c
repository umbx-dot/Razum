#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "checking/checking.h"

bool internal_arm64_double(InternalProgram *program, const Expression *value) {
    if (!is_floating(value->type)) {
        if (!internal_arm64_expression(program, value)) {
            return false;
        }
        Arm64FloatUnary conversion = value->type == TYPE_ULONG ? ARM64_FLOAT_FROM_UNSIGNED : ARM64_FLOAT_FROM_SIGNED;
        internal_arm64_float_unary(program, conversion, ENCODER_ARM64_FLOAT0, ENCODER_RAX);
        return true;
    }
    const Expression *folded = fold_constant(value, program->cpu);
    if (folded != NULL && folded->kind == EXPRESSION_DOUBLE) {
        internal_arm64_float_literal(program, ENCODER_ARM64_FLOAT0, folded->double_literal);
        return true;
    }
    bool narrow = value->type == TYPE_FLOAT;
    switch (value->kind) {
        case EXPRESSION_NAME:
        case EXPRESSION_INDEX:
        case EXPRESSION_FIELD:
        case EXPRESSION_DEREF: {
            int offset = value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
            unsigned size = narrow ? 4 : 8;
            if (offset >= 0) {
                internal_arm64_stack(program, true, ENCODER_ARM64_FLOAT0, offset, size, false);
            } else {
                if (!internal_arm64_place(program, value)) {
                    return false;
                }
                internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_ARM64_FLOAT0, ENCODER_RAX, size);
            }
            break;
        }
        case EXPRESSION_CALL:
            if (!internal_arm64_call(program, value)) {
                return false;
            }
            break;
        case EXPRESSION_CAST:
            if (!internal_arm64_double(program, value->cast.operand)) {
                return false;
            }
            narrow = narrow && value->cast.operand->type != TYPE_FLOAT;
            if (narrow) {
                internal_arm64_float_unary(program, ARM64_FLOAT_NARROW, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
            }
            break;
        case EXPRESSION_UNARY:
            if (value->unary.operator != OP_NEGATE || !internal_arm64_double(program, value->unary.operand)) {
                return false;
            }
            internal_arm64_float_unary(program, ARM64_FLOAT_NEGATE, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
            return true;
        case EXPRESSION_BINARY:
            return internal_arm64_float_binary(program, value);
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_arm64_double(program, value->conditional.when_true)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_arm64_double(program, value->conditional.when_false)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        default:
            return false;
    }
    if (narrow) {
        internal_arm64_float_unary(program, ARM64_FLOAT_WIDEN, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
    }
    return true;
}
#endif
