#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "codegen/codegen.h"

bool internal_riscv64_index(InternalProgram *program, const Expression *value) {
    const Expression *base = value->index.base;
    int width = internal_riscv64_array_width(base->shape);
    if (base->kind != EXPRESSION_NAME || width == 0) {
        return false;
    }
    int offset = internal_local(program, base->name.symbol);
    if (offset < 0) {
        return false;
    }
    const Expression *index = value->index.index;
    if (!internal_riscv64_value(program, index, TYPE_LONG)) {
        return false;
    }
    if (value->index.needs_bounds_check && !index_range_covers(program->index_range, value)) {
        if (!internal_riscv64_array_length(program, base, ENCODER_RCX)) {
            return false;
        }
        internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_ABOVE_EQUAL);
    }
    internal_instruction(program, ENCODER_RISCV64_SCALE_INDEX, ENCODER_RAX, width == 8 ? 3 : 2);
    internal_instruction(program, base->name.symbol->is_reference ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_ADDRESS_STACK,
                         ENCODER_RCX, (uint32_t)offset);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
    return true;
}
#endif
