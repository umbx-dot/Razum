#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "checking/checking.h"

bool internal_expression(InternalProgram *program, const Expression *value) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        return internal_arm64_expression(program, value);
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64) {
        return internal_riscv64_expression(program, value);
    }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu) && value->kind == EXPRESSION_NEW) {
        return internal_linux32_allocate(program, value, false);
    }
    if (linux32_cpu(program->cpu) && value->kind == EXPRESSION_ADDRESS) {
        return internal_linux32_place(program, value->unary.operand);
    }
    if (linux32_cpu(program->cpu) && (value->kind == EXPRESSION_INDEX || value->kind == EXPRESSION_DEREF)) {
        return internal_linux32_index(program, value, NULL, OP_ASSIGN);
    }
    if (linux32_cpu(program->cpu) && value->kind == EXPRESSION_FIELD && value->field.is_length &&
        value->field.base->type == TYPE_ARRAY) {
        const Expression *base = value->field.base;
        if (base->shape->count >= 0) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)base->shape->count);
        } else if (base->kind == EXPRESSION_NAME && base->name.symbol->length_label != NULL) {
            int offset = internal_local(program, base->name.symbol);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset + 4);
        } else if (internal_linux32_array(program, base)) {
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
        } else {
            return false;
        }
        return true;
    }
    if (linux32_cpu(program->cpu) && value->kind == EXPRESSION_CALL) {
        return internal_linux32_call(program, value);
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
#ifdef RAZUM_LINUX32_ENCODER
        if (linux32_cpu(program->cpu) && value->name.moves_owner) {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)offset);
        }
#endif
        return true;
    }
    if (value->kind == EXPRESSION_UNARY && value->type == TYPE_INT && value->unary.operator == OP_NEGATE) {
        if (!internal_expression(program, value->unary.operand)) {
            return false;
        }
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        return internal_arithmetic(program, OP_SUBTRACT, TYPE_INT);
    }
    return value->kind == EXPRESSION_BINARY && value->binary.operation == TYPE_INT &&
           internal_pair(program, value->binary.left, value->binary.right, TYPE_INT) &&
           internal_arithmetic(program, value->binary.operator, TYPE_INT);
}
#endif
