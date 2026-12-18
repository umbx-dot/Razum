#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_float_assign(InternalProgram *program, const Symbol *symbol, const Expression *target,
                                   const Expression *value, Operator op) {
    ValueType type = symbol == NULL ? target->type : symbol->type;
    int offset = symbol != NULL ? internal_local(program, symbol) :
                 target->kind == EXPRESSION_INDEX ? internal_riscv64_index_slot(program, target) : -1;
    bool single = type == TYPE_FLOAT;
    int reg = value == NULL ? ENCODER_RISCV64_ZERO : ENCODER_RISCV64_FLOAT0;
    if (value != NULL && !internal_riscv64_value(program, value, op == OP_ASSIGN ? type : TYPE_DOUBLE)) {
        return false;
    }
    if (offset < 0) {
        if (symbol != NULL || program->spills == 32) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, reg, 0);
        program->spills++;
        bool addressed = internal_riscv64_place(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, reg, 0);
    }
    if (op != OP_ASSIGN) {
        internal_riscv64_float_op(program, RISCV64_FP_MOVE, ENCODER_RISCV64_FLOAT1, reg, ENCODER_RISCV64_ZERO);
        if (offset >= 0) {
            internal_instruction(program, single ? ENCODER_LOAD_STACK32 : ENCODER_RISCV64_LOAD_STACK64, reg, (uint32_t)offset);
        } else {
            internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, reg, ENCODER_RAX, !single);
        }
        if (single) {
            internal_riscv64_float_op(program, RISCV64_FP_WIDEN, reg, reg, ENCODER_RISCV64_ZERO);
        }
        if (!internal_riscv64_float_arithmetic(program, op)) {
            return false;
        }
        if (single) {
            internal_riscv64_float_op(program, RISCV64_FP_NARROW, reg, reg, ENCODER_RISCV64_ZERO);
        }
    }
    if (offset >= 0) {
        internal_instruction(program, single ? ENCODER_STORE_STACK32 : ENCODER_STORE_STACK64, reg, (uint32_t)offset);
    } else {
        internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, reg, ENCODER_RAX, !single);
    }
    return true;
}
#endif
