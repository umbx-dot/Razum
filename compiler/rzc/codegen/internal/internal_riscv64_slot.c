#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_slot(const Function *function, const Symbol *symbol) {
    int offset = 0;
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (parameter->symbol == symbol) {
            return offset;
        }
        offset += parameter->type == TYPE_ARRAY && parameter->shape->count < 0 ? 16 : 8;
    }
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *local = LIST_AT(function->locals, Symbol, index);
        bool fixed_array = internal_riscv64_fixed_array(local);
        bool view = local->is_reference && local->length_label != NULL && internal_riscv64_array_width(local->shape) != 0;
        int size = view ? 16 : 8;
        if (fixed_array) {
            int width = internal_riscv64_array_width(local->shape);
            if (local->shape->count > (ENCODER_RISCV64_FRAME_MAX - offset) / width) {
                return -1;
            }
            size = (local->shape->count * width + 7) & -8;
        }
        if (local == symbol) {
            bool scalar = internal_riscv64_scalar(local->type) || is_floating(local->type);
            return fixed_array || view || (!local->is_reference && scalar) ? offset : -1;
        }
        if (size > ENCODER_RISCV64_FRAME_MAX - offset) {
            return -1;
        }
        offset += size;
    }
    return symbol == NULL ? (offset + 15) & -16 : -1;
}
#endif
