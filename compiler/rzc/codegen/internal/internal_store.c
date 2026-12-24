#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op) {
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64) {
        return internal_arm64_store(program, symbol, value, op);
    }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        return internal_linux32_store(program, symbol, value, op);
    }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64 && symbol != NULL && is_floating(symbol->type)) {
        return internal_riscv64_float_assign(program, symbol, NULL, value, op);
    }
#endif
    if (program->cpu == TARGET_CPU_RISCV64 && (symbol == NULL || !internal_riscv64_scalar(symbol->type))) {
        return false;
    }
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    bool wide = riscv64 && internal_riscv64_register64(symbol->type);
    if (value == NULL) {
#ifdef RAZUM_RISCV64_ENCODER
        if (riscv64 && symbol->type == TYPE_STRING) {
            int empty = internal_string_data(program, "", 0);
            if (empty < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)empty);
        } else
#endif
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
#ifdef RAZUM_RISCV64_ENCODER
    } else if (riscv64) {
        if (!internal_riscv64_value(program, value, symbol->type)) {
            return false;
        }
#endif
    } else if (!internal_expression(program, value)) {
        return false;
    }
    if (op != OP_ASSIGN) {
        internal_instruction(program, wide ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset);
        if (!internal_arithmetic(program, op, symbol->type)) {
            return false;
        }
#ifdef RAZUM_RISCV64_ENCODER
        if (riscv64 && is_integer(symbol->type) && type_info(symbol->type)->size < 4) {
            internal_riscv64_narrow(program, symbol->type);
        }
#endif
    }
    internal_instruction(program, wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
    return true;
}
#endif
