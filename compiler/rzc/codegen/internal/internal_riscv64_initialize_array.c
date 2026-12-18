#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_initialize_array(InternalProgram *program, const Symbol *symbol, const Expression *value) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || (value != NULL && value->kind != EXPRESSION_LIST)) {
        return false;
    }
    ValueType type = symbol->shape->element->kind;
    int width = internal_riscv64_array_width(symbol->shape);
    bool wide = width == 8;
    int reg = is_floating(type) ? ENCODER_RISCV64_FLOAT0 : ENCODER_RAX;
    int count = value == NULL ? 0 : value->list.count;
    int zero_count = symbol->shape->count - count;
    if (zero_count < 0) {
        return false;
    }
    EncoderOperation store = wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32;
    for (int index = 0; index < count; index++) {
        if (!internal_riscv64_value(program, LIST_AT(value->list, Expression, index), type)) {
            return false;
        }
        internal_instruction(program, store, reg, (uint32_t)(offset + index * width));
    }
    int tail = offset + count * width;
    if (zero_count <= 4) {
        for (int index = 0; index < zero_count; index++) {
            internal_instruction(program, store, ENCODER_RISCV64_ZERO, (uint32_t)(tail + index * width));
        }
        return true;
    }
    int loop = internal_label(program);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, (uint32_t)tail);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RDX, (uint32_t)(tail + zero_count * width));
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)width);
    internal_instruction(program, ENCODER_LABEL, loop, 0);
    internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, ENCODER_RISCV64_ZERO, ENCODER_RCX, wide);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RCX, ENCODER_RDX);
    internal_instruction(program, ENCODER_JUMP_IF, loop, ENCODER_NOT_EQUAL);
    return true;
}
#endif
