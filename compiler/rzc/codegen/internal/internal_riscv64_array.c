#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_array(InternalProgram *program, const Expression *value) {
    if (value == NULL) {
        return false;
    }
    if (value->kind == EXPRESSION_NEW) {
        return internal_riscv64_allocate(program, value, true);
    }
    if (internal_riscv64_array_width(value->shape) == 0) {
        return false;
    }
    switch (value->kind) {
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            if (symbol->kind == SYMBOL_GLOBAL) {
                return value->shape->count >= 0 && internal_riscv64_global(program, symbol) &&
                       internal_riscv64_array_length(program, value, ENCODER_RISCV64_LENGTH);
            }
            int offset = internal_local(program, symbol);
            if (offset < 0 || !internal_riscv64_array_length(program, value, ENCODER_RISCV64_LENGTH)) {
                return false;
            }
            internal_instruction(program, symbol->is_reference ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_ADDRESS_STACK,
                                 ENCODER_RAX, (uint32_t)offset);
            if (value->name.moves_owner) {
                internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_ZERO, (uint32_t)offset);
                internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_ZERO, (uint32_t)offset + 8);
            }
            return true;
        }
        case EXPRESSION_CALL:
            return value->call.is_slice || value->call.shrinks_array ? internal_riscv64_slice(program, value) :
                   internal_riscv64_call(program, value);
        case EXPRESSION_FIELD:
        case EXPRESSION_INDEX:
            return value->shape->count >= 0 && internal_riscv64_place(program, value) &&
                   internal_riscv64_array_length(program, value, ENCODER_RISCV64_LENGTH);
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_riscv64_array(program, value->conditional.when_true)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_riscv64_array(program, value->conditional.when_false)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        default:
            return false;
    }
}
#endif
