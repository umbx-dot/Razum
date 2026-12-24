#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
static bool store_wide(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
    bool shift = op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT;
    if (symbol->kind == SYMBOL_GLOBAL) {
        if (op == OP_ASSIGN) {
            if (value == NULL) {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
            } else if (!internal_linux32_value(program, value, symbol->type)) {
                return false;
            }
            internal_linux32_save(program, true);
            if (!internal_linux32_global(program, symbol)) {
                return false;
            }
            internal_linux32_wide_store(program);
            return true;
        }
        if (program->spills >= 31 || !internal_linux32_global(program, symbol)) {
            return false;
        }
        internal_linux32_wide_load(program);
        if (symbol->type == TYPE_DOUBLE) {
            internal_linux32_push_wide(program);
            if (!internal_linux32_value(program, value, TYPE_DOUBLE) ||
                !internal_linux32_float_apply(program, op, TYPE_DOUBLE)) {
                return false;
            }
        } else {
            internal_linux32_save(program, true);
            if (!internal_linux32_value(program, value, shift ? TYPE_INT : symbol->type) ||
                !internal_linux32_wide_binary(program, op, symbol->type)) {
                return false;
            }
        }
        internal_linux32_save(program, true);
        if (!internal_linux32_global(program, symbol)) {
            return false;
        }
        internal_linux32_wide_store(program);
        return true;
    }
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    int lo_off = internal_linux32_lo(program->cpu);
    int hi_off = internal_linux32_hi(program->cpu);
    if (op == OP_ASSIGN) {
        if (value == NULL) {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        } else if (!internal_linux32_value(program, value, symbol->type)) {
            return false;
        }
    } else {
        if (program->spills >= 31) {
            return false;
        }
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)(offset + lo_off));
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)(offset + hi_off));
        if (symbol->type == TYPE_DOUBLE) {
            internal_linux32_push_wide(program);
            if (!internal_linux32_value(program, value, TYPE_DOUBLE) ||
                !internal_linux32_float_apply(program, op, TYPE_DOUBLE)) {
                return false;
            }
        } else {
            internal_linux32_save(program, true);
            if (!internal_linux32_value(program, value, shift ? TYPE_INT : symbol->type) ||
                !internal_linux32_wide_binary(program, op, symbol->type)) {
                return false;
            }
        }
    }
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)(offset + lo_off));
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)(offset + hi_off));
    return true;
}

bool internal_linux32_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
    if (symbol == NULL || !internal_linux32_scalar(symbol->type)) {
        return false;
    }
    if (internal_linux32_wide(symbol->type)) {
        return store_wide(program, symbol, value, op);
    }
    if (symbol->type == TYPE_FLOAT && op != OP_ASSIGN) {
        if (program->spills >= 30) {
            return false;
        }
        if (symbol->kind == SYMBOL_GLOBAL) {
            if (!internal_linux32_global(program, symbol)) {
                return false;
            }
            internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        } else {
            int offset = internal_local(program, symbol);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
        }
        if (!internal_linux32_float_call1(program, "sf_f32_to_f64", false)) {
            return false;
        }
        internal_linux32_push_wide(program);
        if (!internal_linux32_value(program, value, TYPE_DOUBLE) ||
            !internal_linux32_float_apply(program, op, TYPE_FLOAT)) {
            return false;
        }
        if (symbol->kind == SYMBOL_GLOBAL) {
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            if (!internal_linux32_global(program, symbol)) {
                return false;
            }
            internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
            return true;
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)internal_local(program, symbol));
        return true;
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
