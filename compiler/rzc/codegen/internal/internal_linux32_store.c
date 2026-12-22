#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
    if (symbol == NULL || !internal_linux32_scalar(symbol->type)) {
        return false;
    }
    int width = internal_linux32_width(symbol->type);
    if (value == NULL) {
        if (symbol->type == TYPE_STRING) {
            int empty = internal_string_data(program, "", 0);
            if (empty < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)empty);
        } else {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        }
    } else if (!internal_linux32_value(program, value, symbol->type)) {
        return false;
    }
    if (symbol->kind == SYMBOL_GLOBAL) {
        int sign = is_integer(symbol->type) && type_info(symbol->type)->is_signed ? 1 : 0;
        if (op != OP_ASSIGN) {
            if (program->spills >= 32) {
                return false;
            }
            internal_linux32_save(program, false);
            if (!internal_linux32_global(program, symbol)) {
                return false;
            }
            internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
            program->spills--;
            if (!internal_arithmetic(program, op, symbol->type)) {
                return false;
            }
            internal_linux32_narrow(program, symbol->type);
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        if (!internal_linux32_global(program, symbol)) {
            return false;
        }
        internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)width);
        return true;
    }
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    bool indirect = width < 4 && (symbol->address_taken || symbol->reference_exposed);
    if (!indirect) {
        if (op != OP_ASSIGN) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset);
            if (!internal_arithmetic(program, op, symbol->type)) {
                return false;
            }
            internal_linux32_narrow(program, symbol->type);
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
        return true;
    }
    int bias = internal_linux32_bias(program->cpu, symbol->type);
    if (op != OP_ASSIGN) {
        if (program->spills >= 32) {
            return false;
        }
        int sign = is_integer(symbol->type) && type_info(symbol->type)->is_signed ? 1 : 0;
        internal_linux32_save(program, false);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + 8 + bias));
        internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        program->spills--;
        if (!internal_arithmetic(program, op, symbol->type)) {
            return false;
        }
        internal_linux32_narrow(program, symbol->type);
    }
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + bias));
    internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)width);
    return true;
}
#endif
