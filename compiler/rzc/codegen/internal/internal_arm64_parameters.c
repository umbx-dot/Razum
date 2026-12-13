#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_parameters(PointerList parameters, bool shapes, int locations[], int *stack_size) {
    int slots = 0;
    int general = 0;
    int floating = 0;
    int stacked = 0;
    for (int index = 0; index < parameters.count; index++) {
        const Shape *shape = shapes ? LIST_AT(parameters, Shape, index) : LIST_AT(parameters, Parameter, index)->shape;
        if (internal_arm64_storage(shape, is_aggregate(shape->kind)) < 0) {
            return -1;
        }
        bool real = is_floating(shape->kind);
        int width = shape->kind == TYPE_ARRAY && shape->count < 0 ? 2 : 1;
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
