#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "checking/checking.h"

#ifdef RAZUM_RISCV64_ENCODER
static bool riscv64_condition_value(InternalProgram *program, const Expression *value) {
    return (value->type == TYPE_BOOL || (is_integer(value->type) && type_info(value->type)->size <= 4)) &&
           internal_expression(program, value);
}

static bool riscv64_logical(InternalProgram *program, const Expression *value) {
    bool either = value->binary.operator == OP_OR;
    if (!riscv64_condition_value(program, value->binary.left)) {
        return false;
    }
    int constant = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, constant, either ? ENCODER_NOT_EQUAL : ENCODER_EQUAL);
    if (!riscv64_condition_value(program, value->binary.right)) {
        return false;
    }
    if (value->binary.right->type != TYPE_BOOL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_arithmetic(program, OP_NOT_EQUAL);
    }
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, constant, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, either ? 1 : 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    return true;
}
#endif

bool internal_expression(InternalProgram *program, const Expression *value) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        return internal_arm64_expression(program, value);
    }
#endif
    if (internal_constant(value)) {
        const Expression *folded = fold_constant(value, program->cpu);
        if (folded != NULL && folded->kind == EXPRESSION_INT) {
            uint32_t bits = (uint32_t)folded->int_literal.value;
            internal_instruction(program, bits == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, bits);
            return true;
        }
    }
    if (value->kind == EXPRESSION_NAME) {
        int offset = internal_local(program, value->name.symbol);
        if (offset < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
        return true;
    }
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64 && value->kind == EXPRESSION_CALL && value->type == TYPE_INT) {
        return internal_riscv64_call(program, value);
    }
    if (program->cpu == TARGET_CPU_RISCV64 && value->kind == EXPRESSION_BINARY &&
        (value->binary.operator == OP_AND || value->binary.operator == OP_OR)) {
        return riscv64_logical(program, value);
    }
    if (program->cpu == TARGET_CPU_RISCV64 && value->kind == EXPRESSION_BINARY &&
        (value->binary.operator == OP_EQUAL || value->binary.operator == OP_NOT_EQUAL) &&
        value->binary.left->type == TYPE_BOOL && value->binary.right->type == TYPE_BOOL) {
        return internal_pair(program, value->binary.left, value->binary.right) && internal_arithmetic(program, value->binary.operator);
    }
    if (program->cpu == TARGET_CPU_RISCV64 && value->kind == EXPRESSION_UNARY &&
        (value->unary.operator == OP_BIT_NOT || value->unary.operator == OP_NOT)) {
        if (!riscv64_condition_value(program, value->unary.operand)) {
            return false;
        }
        bool bits = value->unary.operator == OP_BIT_NOT;
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, bits ? UINT32_MAX : 0);
        return internal_arithmetic(program, bits ? OP_BIT_XOR : OP_EQUAL);
    }
#endif
    if (value->kind == EXPRESSION_UNARY && value->type == TYPE_INT && value->unary.operator == OP_NEGATE) {
        if (!internal_expression(program, value->unary.operand)) {
            return false;
        }
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        return internal_arithmetic(program, OP_SUBTRACT);
    }
    return value->kind == EXPRESSION_BINARY && value->binary.operation == TYPE_INT &&
           internal_pair(program, value->binary.left, value->binary.right) &&
           internal_arithmetic(program, value->binary.operator);
}
#endif
