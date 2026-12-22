#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool internal_pair(InternalProgram *program, const Expression *left, const Expression *right, ValueType type) {
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        if (program->optimize && internal_linux32_scalar(type)) {
            const Symbol *symbol = left->kind == EXPRESSION_NAME ? left->name.symbol : NULL;
            int slot = symbol != NULL && !symbol->address_taken && !symbol->reference_exposed &&
                       !left->name.moves_owner && left->type == type ? internal_local(program, symbol) : -1;
            if (slot >= 0 || (left->kind == EXPRESSION_INT && left->type == type)) {
                if (!internal_linux32_value(program, right, type)) {
                    return false;
                }
                if (slot >= 0) {
                    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)slot);
                } else {
                    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)left->int_literal.value);
                }
                return true;
            }
        }
        if (program->spills == 32 || !internal_linux32_value(program, left, type)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool ok = internal_linux32_value(program, right, type);
        program->spills--;
        if (ok) {
            internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        }
        return ok;
    }
#endif
    if (program->spills == 32) {
        return false;
    }
#ifdef RAZUM_RISCV64_ENCODER
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    bool supported = riscv64 ? internal_riscv64_value(program, left, type) : internal_expression(program, left);
#else
    (void)type;
    bool supported = internal_expression(program, left);
#endif
    if (!supported) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
#ifdef RAZUM_RISCV64_ENCODER
    supported = riscv64 ? internal_riscv64_value(program, right, type) : internal_expression(program, right);
#else
    supported = internal_expression(program, right);
#endif
    program->spills--;
    if (supported) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    }
    return supported;
}
#endif
