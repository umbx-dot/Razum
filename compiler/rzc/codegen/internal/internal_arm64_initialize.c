#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_initialize(InternalProgram *program, const Shape *shape, int offset, const Expression *value) {
    if (internal_arm64_scalar(shape->kind)) {
        if (value == NULL) {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        } else if (!internal_arm64_value(program, value, shape->kind)) {
            return false;
        }
        internal_arm64_stack(program, false, ENCODER_RAX, offset, (unsigned)type_info(shape->kind)->size, false);
        return true;
    }
    int bytes = internal_arm64_storage(shape, false);
    if (bytes < 0 || (value != NULL && value->kind != EXPRESSION_LIST)) {
        return false;
    }
    int count = value == NULL ? 0 : value->list.count;
    int elements = shape->kind == TYPE_ARRAY ? shape->count : shape->structure->fields.count;
    if (bytes > 0 && count < elements) {
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_arm64_immediate(program, ENCODER_RDX, (uint64_t)bytes);
        internal_instruction(program, ENCODER_ARM64_CLEAR_MEMORY, 0, 0);
    }
    for (int index = 0; index < count; index++) {
        const Shape *item;
        int at;
        if (shape->kind == TYPE_ARRAY) {
            item = shape->element;
            at = offset + index * shape_size(item);
        } else {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            item = field->shape;
            at = offset + field->offset;
        }
        if (!internal_arm64_initialize(program, item, at, LIST_AT(value->list, Expression, index))) {
            return false;
        }
    }
    return true;
}
#endif
