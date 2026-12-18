#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "codegen/codegen.h"

bool internal_riscv64_index(InternalProgram *program, const Expression *value) {
    const Expression *base = value->index.base;
    if (base->kind != EXPRESSION_NAME || !internal_riscv64_fixed_array(base->name.symbol)) {
        return false;
    }
    int offset = internal_local(program, base->name.symbol);
    if (offset < 0) {
        return false;
    }
    const Expression *index = value->index.index;
    int length = base->shape->count;
    int shift = internal_riscv64_wide(value->type) ? 3 : 2;
    if (!internal_riscv64_value(program, index, TYPE_LONG)) {
        return false;
    }
    if (value->index.needs_bounds_check && !index_range_covers(program->index_range, value)) {
        if (program->bounds_fault_label == 0) {
            program->bounds_fault_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)length);
        internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, ENCODER_ABOVE_EQUAL);
    }
    internal_instruction(program, ENCODER_RISCV64_SCALE_INDEX, ENCODER_RAX, (uint32_t)shift);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, (uint32_t)offset);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
    return true;
}
#endif
