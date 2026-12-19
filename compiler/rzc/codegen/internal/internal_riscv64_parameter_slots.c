#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_parameter_slots(PointerList parameters, bool shapes, int locations[], int *stack_size) {
    int slots = 0;
    int general = 0;
    int floating = 0;
    int stacked = 0;
    for (int index = 0; index < parameters.count; index++) {
        const Parameter *parameter = shapes ? NULL : LIST_AT(parameters, Parameter, index);
        const Shape *shape = shapes ? LIST_AT(parameters, Shape, index) : parameter->shape;
        ValueType type = shape->kind;
        bool real = is_floating(type);
        int width = 1;
        if (internal_riscv64_array_width(shape) != 0) {
            width = shape->count < 0 ? 2 : 1;
        } else if (type == TYPE_STRUCT && internal_riscv64_storage(shape) >= 0) {
            width = 1;
        } else if (!(internal_riscv64_scalar(type) || real) || (parameter != NULL && parameter->symbol->is_reference)) {
            return -1;
        }
        if (slots > ENCODER_RISCV64_ARGUMENT_SLOTS - width) {
            return -1;
        }
        for (int part = 0; part < width; part++) {
            int location;
            if (real && floating < ENCODER_RISCV64_ARGUMENTS) {
                location = ENCODER_RISCV64_FLOAT0 + floating++;
            } else if (general < ENCODER_RISCV64_ARGUMENTS) {
                location = ENCODER_RISCV64_FIRST_ARGUMENT + general++;
            } else {
                location = -1 - stacked++ * 8;
            }
            if (locations != NULL) {
                locations[slots] = location;
            }
            slots++;
        }
    }
    if (stack_size != NULL) {
        *stack_size = (stacked * 8 + 15) & -16;
    }
    return slots;
}
#endif
