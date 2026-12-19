#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "codegen/codegen.h"

bool internal_riscv64_index(InternalProgram *program, const Expression *value) {
    const Expression *base = value->index.base;
    int width = internal_riscv64_array_width(base->shape);
    const Expression *index = value->index.index;
    if (base->type == TYPE_STRING || base->type == TYPE_POINTER) {
        int element = base->type == TYPE_STRING ? 1 : internal_riscv64_storage(value->shape);
        if (element <= 0 || program->spills == 32 ||
            !internal_riscv64_value(program, index, TYPE_LONG)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool supported = internal_riscv64_expression(program, base);
        program->spills--;
        if (!supported) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_riscv64_scale(program, ENCODER_RCX, element);
        internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (width == 0) {
        return false;
    }
    bool named = base->kind == EXPRESSION_NAME && base->name.symbol->kind != SYMBOL_GLOBAL;
    int offset = named ? internal_local(program, base->name.symbol) : -1;
    if (named) {
        if (offset < 0 || !internal_riscv64_value(program, index, TYPE_LONG)) {
            return false;
        }
        if (value->index.needs_bounds_check && !index_range_covers(program->index_range, value)) {
            if (!internal_riscv64_array_length(program, base, ENCODER_RCX)) {
                return false;
            }
            internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_ABOVE_EQUAL);
        }
        internal_riscv64_scale(program, ENCODER_RAX, width);
        internal_instruction(program, base->name.symbol->is_reference ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_ADDRESS_STACK,
                             ENCODER_RCX, (uint32_t)offset);
        internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (program->spills == 32 || !internal_riscv64_value(program, index, TYPE_LONG)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    bool supported = internal_riscv64_array(program, base);
    program->spills--;
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    if (value->index.needs_bounds_check && !index_range_covers(program->index_range, value)) {
        internal_riscv64_bounds(program, ENCODER_RCX, ENCODER_RISCV64_LENGTH, ENCODER_ABOVE_EQUAL);
    }
    internal_riscv64_scale(program, ENCODER_RCX, width);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
    return true;
}
#endif
