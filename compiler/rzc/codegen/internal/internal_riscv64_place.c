#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_place(InternalProgram *program, const Expression *value) {
    switch (value->kind) {
        case EXPRESSION_FUNCTION:
            return internal_riscv64_expression(program, value);
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            if (symbol->kind == SYMBOL_GLOBAL) {
                return internal_riscv64_global(program, symbol);
            }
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
        case EXPRESSION_FIELD: {
            const Expression *base = value->field.base;
            const Field *field = value->field.field;
            if (field == NULL || !(base->type == TYPE_POINTER ? internal_riscv64_expression(program, base) :
                                  internal_riscv64_place(program, base))) {
                return false;
            }
            if (field->offset > 2047) {
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)field->offset);
                internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
            } else if (field->offset != 0) {
                internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, (uint32_t)field->offset);
            }
            return true;
        }
        default:
            return false;
    }
}
#endif
