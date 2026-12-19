#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_array_length(InternalProgram *program, const Expression *value, int reg) {
    if (internal_riscv64_array_width(value->shape) == 0) {
        return false;
    }
    if (value->kind == EXPRESSION_FIELD && managed_array(value->shape)) {
        if (!internal_riscv64_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, 8);
        internal_riscv64_memory(program, true, reg, ENCODER_RAX, TYPE_LONG);
        return true;
    }
    if (value->kind != EXPRESSION_NAME) {
        if (value->shape->count < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, reg, (uint32_t)value->shape->count);
        return true;
    }
    const Symbol *symbol = value->name.symbol;
    if (symbol->kind == SYMBOL_GLOBAL) {
        if (value->shape->count < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, reg, (uint32_t)value->shape->count);
        return true;
    }
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    if (symbol->length_label != NULL) {
        internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, reg, (uint32_t)offset + 8);
    } else if (value->shape->count >= 0) {
        internal_instruction(program, ENCODER_MOV_IMM, reg, (uint32_t)value->shape->count);
    } else {
        return false;
    }
    return true;
}
#endif
