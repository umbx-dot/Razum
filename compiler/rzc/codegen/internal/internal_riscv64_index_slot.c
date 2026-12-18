#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
int internal_riscv64_index_slot(const InternalProgram *program, const Expression *value) {
    const Expression *base = value->index.base;
    const Expression *index = value->index.index;
    if (index->kind != EXPRESSION_INT || base->kind != EXPRESSION_NAME || !internal_riscv64_fixed_array(base->name.symbol) ||
        index->int_literal.value < 0 || index->int_literal.value >= base->shape->count) {
        return -1;
    }
    int offset = internal_local(program, base->name.symbol);
    return offset < 0 ? -1 : offset + (int)index->int_literal.value * shape_size(value->shape);
}
#endif
