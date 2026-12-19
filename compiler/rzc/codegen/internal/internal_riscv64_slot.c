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
        bool view = local->is_reference && local->length_label != NULL && internal_riscv64_array_width(local->shape) != 0;
        int bytes = view ? 16 : !local->is_reference ? internal_riscv64_storage(local->shape) : -1;
        if (bytes < 0 || bytes > ENCODER_RISCV64_FRAME_MAX - offset) {
            return -1;
        }
        if (local == symbol) {
            return offset;
        }
        offset += (bytes + 7) & -8;
    }
    return symbol == NULL ? (offset + 15) & -16 : -1;
}
#endif
