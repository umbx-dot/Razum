#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_initialize_stack(InternalProgram *program, const Shape *shape, int offset, const Expression *value) {
    int size = internal_riscv64_storage(shape);
    if (offset < 0 || size < 0) {
        return false;
    }
    if (value == NULL) {
        internal_riscv64_clear_stack(program, offset, size);
        return true;
    }
    if (!is_aggregate(shape->kind)) {
        if (!internal_riscv64_value(program, value, shape->kind)) {
            return false;
        }
        int reg = is_floating(shape->kind) ? ENCODER_RISCV64_FLOAT0 : ENCODER_RAX;
        internal_riscv64_stack_value(program, false, reg, offset, shape->kind);
        return true;
    }
    if (value->kind != EXPRESSION_LIST) {
        return false;
    }
    int count = value->list.count;
    if (shape->kind == TYPE_ARRAY) {
        int width = internal_riscv64_storage(shape->element);
        if (count > shape->count) {
            return false;
        }
        for (int index = 0; index < count; index++) {
            if (!internal_riscv64_initialize_stack(program, shape->element, offset + index * width,
                                                 LIST_AT(value->list, Expression, index))) {
                return false;
            }
        }
        internal_riscv64_clear_stack(program, offset + count * width, size - count * width);
        return true;
    }
    if (count > shape->structure->fields.count) {
        return false;
    }
    if (count < shape->structure->fields.count) {
        internal_riscv64_clear_stack(program, offset, size);
    }
    for (int index = 0; index < count; index++) {
        const Field *field = LIST_AT(shape->structure->fields, Field, index);
        if (!internal_riscv64_initialize_stack(program, field->shape, offset + field->offset,
                                             LIST_AT(value->list, Expression, index))) {
            return false;
        }
    }
    return true;
}
#endif
