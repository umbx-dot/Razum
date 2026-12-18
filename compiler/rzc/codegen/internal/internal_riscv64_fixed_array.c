#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_fixed_array(const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_LOCAL || symbol->is_reference || symbol->type != TYPE_ARRAY ||
        managed_array(symbol->shape) || symbol->shape->count < 0) {
        return false;
    }
    return internal_riscv64_array_width(symbol->shape) != 0;
}
#endif
