#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "checking/checking.h"

static bool riscv64_logical(InternalProgram *program, const Expression *value) {
    bool either = value->binary.operator == OP_OR;
    if (!internal_riscv64_expression(program, value->binary.left)) {
        return false;
    }
    int constant = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, constant, either ? ENCODER_NOT_EQUAL : ENCODER_EQUAL);
    if (!internal_riscv64_value(program, value->binary.right, TYPE_BOOL)) {
        return false;
    }
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, constant, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, either ? 1 : 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    return true;
}

bool internal_riscv64_expression(InternalProgram *program, const Expression *value) {
    if (!internal_riscv64_scalar(value->type)) {
        return false;
    }
    if (internal_constant(value)) {
        const Expression *folded = fold_constant(value, program->cpu);
        if (folded != NULL && folded->kind == EXPRESSION_INT) {
            int64_t number = folded->int_literal.value;
            if (internal_riscv64_wide(value->type) && number != (int32_t)number) {
                internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RAX, (uint32_t)number,
                                           (uint32_t)((uint64_t)number >> 32));
            } else {
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)number);
            }
            return true;
        }
    }
    switch (value->kind) {
        case EXPRESSION_NAME: {
            int offset = internal_local(program, value->name.symbol);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, internal_riscv64_wide(value->type) ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32,
                                 ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        case EXPRESSION_CALL:
            return internal_riscv64_call(program, value);
        case EXPRESSION_INDEX: {
            bool wide = internal_riscv64_wide(value->type);
            int offset = internal_riscv64_index_slot(program, value);
            if (offset >= 0) {
                internal_instruction(program, wide ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
                return true;
            }
            if (!internal_riscv64_index(program, value)) {
                return false;
            }
            internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RAX, ENCODER_RAX, wide);
            return true;
        }
        case EXPRESSION_FIELD: {
            const Expression *base = value->field.base;
            if (!value->field.is_length || base->kind != EXPRESSION_NAME || !internal_riscv64_fixed_array(base->name.symbol)) {
                return false;
            }
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)base->shape->count);
            return true;
        }
        case EXPRESSION_CAST:
            return internal_riscv64_value(program, value->cast.operand, value->type);
        case EXPRESSION_BINARY: {
            Operator op = value->binary.operator;
            if (op == OP_AND || op == OP_OR) {
                return riscv64_logical(program, value);
            }
            ValueType type = value->binary.operation;
            if ((op == OP_EQUAL || op == OP_NOT_EQUAL) && value->binary.left->type == TYPE_BOOL && value->binary.right->type == TYPE_BOOL) {
                type = TYPE_BOOL;
            }
            return internal_pair(program, value->binary.left, value->binary.right, type) && internal_arithmetic(program, op, type);
        }
        case EXPRESSION_UNARY: {
            Operator op = value->unary.operator;
            const Expression *operand = value->unary.operand;
            if (!internal_riscv64_expression(program, operand)) {
                return false;
            }
            switch (op) {
                case OP_BIT_NOT:
                    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
                    return internal_arithmetic(program, OP_BIT_XOR, operand->type);
                case OP_NOT:
                case OP_NEGATE:
                    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                    return internal_arithmetic(program, op == OP_NOT ? OP_EQUAL : OP_SUBTRACT, operand->type);
                default:
                    return false;
            }
        }
        default:
            return false;
    }
}
#endif
