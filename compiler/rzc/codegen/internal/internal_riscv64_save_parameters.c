#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
static void save_parameter_slot(InternalProgram *program, int slot, int source, bool wide) {
    if (source < 0) {
        uint32_t incoming = (uint32_t)(program->frame + 16 - source - 1);
        source = ENCODER_RCX;
        internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, source, incoming);
    }
    internal_instruction(program, wide ? ENCODER_STORE_STACK64 : ENCODER_STORE_STACK32, source, (uint32_t)slot * 8);
}

void internal_riscv64_save_parameters(InternalProgram *program) {
    int locations[ENCODER_RISCV64_ARGUMENT_SLOTS];
    internal_riscv64_parameter_slots(program->function->parameters, locations, NULL);
    int slot = 0;
    for (int index = 0; index < program->function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(program->function->parameters, Parameter, index);
        bool wide = parameter->type == TYPE_ARRAY || parameter->type == TYPE_DOUBLE || internal_riscv64_wide(parameter->type);
        save_parameter_slot(program, slot, locations[slot], wide);
        slot++;
        if (parameter->type == TYPE_ARRAY && parameter->shape->count < 0) {
            save_parameter_slot(program, slot, locations[slot], true);
            slot++;
        }
    }
}
#endif
