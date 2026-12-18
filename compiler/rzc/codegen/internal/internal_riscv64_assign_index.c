#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_assign_index(InternalProgram *program, const Expression *target, const Expression *value, Operator op) {
    if (is_floating(target->type)) {
        return internal_riscv64_float_assign(program, NULL, target, value, op);
    }
    if (!internal_riscv64_value(program, value, target->type)) {
        return false;
    }
    bool wide = internal_riscv64_wide(target->type);
    int offset = internal_riscv64_index_slot(program, target);
    if (offset < 0) {
        if (program->spills == 32) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool addressed = internal_riscv64_index(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
    if (op != OP_ASSIGN) {
        if (offset >= 0) {
            internal_instruction(program, wide ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset);
        } else {
            internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RCX, ENCODER_RDX, wide);
        }
        if (!internal_arithmetic(program, op, target->type)) {
            return false;
        }
    }
    if (offset >= 0) {
        internal_instruction(program, wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
    } else {
        internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, ENCODER_RAX, ENCODER_RDX, wide);
    }
    return true;
}
#endif
