#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_parameters(const Function *function, int locations[], int *stack_size) {
    int slots = 0;
    int general = 0;
    int floating = 0;
    int stacked = 0;
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (internal_arm64_storage(parameter->shape, parameter->symbol->is_reference) < 0) {
            return -1;
        }
        bool real = is_floating(parameter->type);
        int width = parameter->symbol->length_label == NULL ? 1 : 2;
        if (slots > ENCODER_ARM64_ARGUMENT_SLOTS - width) {
            return -1;
        }
        int *used = real ? &floating : &general;
        int first = real ? ENCODER_ARM64_FLOAT0 : ENCODER_ARM64_FIRST_ARGUMENT;
        for (int position = 0; position < width; position++) {
            locations[slots++] = *used < ENCODER_ARM64_ARGUMENTS ? first + (*used)++ : -1 - 8 * stacked++;
        }
    }
    if (stack_size != NULL) {
        *stack_size = (8 * stacked + 15) & -16;
    }
    return slots;
}
#endif
