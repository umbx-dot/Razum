#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_slot(const Function *function, const Symbol *symbol) {
    if (symbol != NULL && symbol->is_reference) {
        return -1;
    }
    if (symbol != NULL && symbol->kind == SYMBOL_PARAMETER) {
        return internal_riscv64_scalar(symbol->type) ? symbol->parameter_number * 8 : -1;
    }
    int offset = function->parameters.count * 8;
    for (int index = 0; index < function->locals.count; index++) {
        const Symbol *local = LIST_AT(function->locals, Symbol, index);
        bool fixed_array = internal_riscv64_fixed_array(local);
        int size = 8;
        if (fixed_array) {
            int width = shape_size(local->shape->element);
            if (local->shape->count > (ENCODER_RISCV64_FRAME_MAX - offset) / width) {
                return -1;
            }
            size = (local->shape->count * width + 7) & -8;
        }
        if (local == symbol) {
            return fixed_array || internal_riscv64_scalar(local->type) ? offset : -1;
        }
        if (size > ENCODER_RISCV64_FRAME_MAX - offset) {
            return -1;
        }
        offset += size;
    }
    return symbol == NULL ? (offset + 15) & -16 : -1;
}
#endif
