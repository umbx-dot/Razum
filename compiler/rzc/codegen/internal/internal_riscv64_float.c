#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "checking/checking.h"

bool internal_riscv64_float(InternalProgram *program, const Expression *value, bool single) {
    if (!is_floating(value->type)) {
        if (!internal_riscv64_expression(program, value)) {
            return false;
        }
        Riscv64FloatOp op = value->type == TYPE_ULONG ? RISCV64_FP_FROM_ULONG :
                            value->type == TYPE_UINT ? RISCV64_FP_FROM_UINT : RISCV64_FP_FROM_SIGNED;
        internal_riscv64_float_op(program, op, ENCODER_RISCV64_FLOAT0, ENCODER_RAX, ENCODER_RISCV64_ZERO);
        if (single) {
            internal_riscv64_float_op(program, RISCV64_FP_NARROW, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
        }
        return true;
    }
    const Expression *folded = fold_constant(value, program->cpu);
    if (folded != NULL && folded->kind == EXPRESSION_DOUBLE) {
        internal_riscv64_float_literal(program, ENCODER_RISCV64_FLOAT0, folded->double_literal, single);
        return true;
    }
    bool stored_single = value->type == TYPE_FLOAT;
    switch (value->kind) {
        case EXPRESSION_NAME:
        case EXPRESSION_DEREF:
        case EXPRESSION_FIELD:
        case EXPRESSION_INDEX: {
            int offset = value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) :
                         value->kind == EXPRESSION_INDEX ? internal_riscv64_index_slot(program, value) : -1;
            if (offset >= 0) {
                internal_instruction(program, stored_single ? ENCODER_LOAD_STACK32 : ENCODER_RISCV64_LOAD_STACK64,
                                     ENCODER_RISCV64_FLOAT0, (uint32_t)offset);
            } else {
                if (!internal_riscv64_place(program, value)) {
                    return false;
                }
                internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RISCV64_FLOAT0, ENCODER_RAX, !stored_single);
            }
            break;
        }
        case EXPRESSION_CALL:
            if (!internal_riscv64_call(program, value)) {
                return false;
            }
            break;
        case EXPRESSION_CAST:
            if (!internal_riscv64_float(program, value->cast.operand, stored_single)) {
                return false;
            }
            break;
        case EXPRESSION_UNARY:
            if (value->unary.operator != OP_NEGATE || !internal_riscv64_float(program, value->unary.operand, false)) {
                return false;
            }
            internal_riscv64_float_op(program, RISCV64_FP_NEGATE, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
            stored_single = false;
            break;
        case EXPRESSION_BINARY:
            if (!internal_riscv64_float_binary(program, value)) {
                return false;
            }
            stored_single = false;
            break;
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_riscv64_float(program, value->conditional.when_true, stored_single)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_riscv64_float(program, value->conditional.when_false, stored_single)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            break;
        }
        default:
            return false;
    }
    if (stored_single != single) {
        internal_riscv64_float_op(program, single ? RISCV64_FP_NARROW : RISCV64_FP_WIDEN,
                                 ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_FLOAT0, ENCODER_RISCV64_ZERO);
    }
    return true;
}
#endif
