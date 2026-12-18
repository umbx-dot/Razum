#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_fixed_array(const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_LOCAL || symbol->is_reference || symbol->type != TYPE_ARRAY ||
        managed_array(symbol->shape) || symbol->shape->count < 0) {
        return false;
    }
    ValueType element = symbol->shape->element->kind;
    return internal_riscv64_wide(element) || element == TYPE_INT || element == TYPE_UINT;
}
#endif
