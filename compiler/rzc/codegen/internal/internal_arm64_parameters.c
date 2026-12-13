#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_parameters(const Function *function) {
    int slots = 0;
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (internal_arm64_storage(parameter->shape, parameter->symbol->is_reference) < 0) {
            return -1;
        }
        slots += parameter->symbol->length_label == NULL ? 1 : 2;
        if (slots > ENCODER_ARM64_ARGUMENTS) {
            return -1;
        }
    }
    return slots;
}
#endif
