#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_parameter_slots(PointerList parameters) {
    int slots = 0;
    for (int index = 0; index < parameters.count; index++) {
        const Parameter *parameter = LIST_AT(parameters, Parameter, index);
        if (internal_riscv64_array_width(parameter->shape) != 0) {
            slots += parameter->shape->count < 0 ? 2 : 1;
        } else if (internal_riscv64_scalar(parameter->type) && !parameter->symbol->is_reference) {
            slots++;
        } else {
            return -1;
        }
        if (slots > ENCODER_RISCV64_ARGUMENT_SLOTS) {
            return -1;
        }
    }
    return slots;
}
#endif
