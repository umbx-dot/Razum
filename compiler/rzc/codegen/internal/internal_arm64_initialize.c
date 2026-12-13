#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_initialize(InternalProgram *program, const Shape *shape, int offset, const Expression *value) {
    if (managed_array(shape) && value != NULL) {
        if (!internal_arm64_array(program, value)) {
            return false;
        }
        internal_arm64_stack(program, false, ENCODER_RAX, offset, 8, false);
        internal_arm64_stack(program, false, ENCODER_RDX, offset + 8, 8, false);
        return true;
    }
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
    if (bytes < 0) {
        return false;
    }
    if (value != NULL && value->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR) {
        int length = (int)value->string.length + 1;
        int literal = internal_arm64_string(program, value->string.bytes, value->string.length);
        if (literal < 0) {
            return false;
        }
        if (bytes > length) {
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + length));
            internal_arm64_immediate(program, ENCODER_RDX, (uint64_t)(bytes - length));
            internal_instruction(program, ENCODER_ARM64_CLEAR_MEMORY, 0, 0);
        }
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RCX, (uint32_t)literal);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_arm64_copy(program, length);
        return true;
    }
    if (value != NULL && value->kind != EXPRESSION_LIST) {
        bool moves = owned_record(shape);
        if (moves && value->kind == EXPRESSION_CALL) {
            return internal_arm64_call_into(program, value, offset, false);
        }
        int source = moves && value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
        if ((moves && source < 0) || !internal_arm64_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_arm64_copy(program, bytes);
        if (moves) {
            internal_arm64_record_owners(program, shape->structure, source, true);
        }
        return true;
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
