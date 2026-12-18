#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
static void save_parameter_slot(InternalProgram *program, int slot, bool wide) {
    int source = ENCODER_RISCV64_FIRST_ARGUMENT + slot;
    if (slot >= ENCODER_RISCV64_ARGUMENTS) {
        source = ENCODER_RCX;
        uint32_t incoming = (uint32_t)(program->frame + 16 + (slot - ENCODER_RISCV64_ARGUMENTS) * 8);
        internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, source, incoming);
    }
    internal_instruction(program, wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32, source, (uint32_t)slot * 8);
}

void internal_riscv64_save_parameters(InternalProgram *program) {
    int slot = 0;
    for (int index = 0; index < program->function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(program->function->parameters, Parameter, index);
        bool wide = parameter->type == TYPE_ARRAY || internal_riscv64_wide(parameter->type);
        save_parameter_slot(program, slot++, wide);
        if (parameter->type == TYPE_ARRAY && parameter->shape->count < 0) {
            save_parameter_slot(program, slot++, true);
        }
    }
}
#endif
