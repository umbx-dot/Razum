#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_place(InternalProgram *program, const Expression *value) {
    switch (value->kind) {
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            int offset = internal_local(program, symbol);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, symbol->is_reference ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_ADDRESS_STACK,
                                 ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        case EXPRESSION_INDEX:
            return internal_riscv64_index(program, value);
        case EXPRESSION_DEREF:
            return internal_riscv64_expression(program, value->unary.operand);
        default:
            return false;
    }
}
#endif
