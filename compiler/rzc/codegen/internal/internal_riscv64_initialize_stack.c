#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_initialize_stack(InternalProgram *program, const Shape *shape, int offset, const Expression *value) {
    if (managed_array(shape) && value != NULL) {
        if (!internal_riscv64_array(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RAX, (uint32_t)offset);
        internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_LENGTH, (uint32_t)offset + 8);
        return true;
    }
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
    if (value->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR) {
        int length = (int)value->string.length + 1;
        int literal = internal_string_data(program, value->string.bytes, value->string.length);
        if (literal < 0 || length > size) {
            return false;
        }
        if (size > length) {
            internal_riscv64_clear_stack(program, offset + length, size - length);
        }
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RCX, (uint32_t)literal);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_riscv64_copy(program, length, false);
        return true;
    }
    if (value->kind != EXPRESSION_LIST) {
        bool moves = owned_record(shape);
        if (moves && value->kind == EXPRESSION_CALL) {
            return internal_riscv64_call_into(program, value, offset, false);
        }
        int source = moves && value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
        if ((moves && source < 0) || !internal_riscv64_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_riscv64_copy(program, size, (offset & 7) == 0 && shape_alignment(shape) >= 8);
        if (moves) {
            internal_riscv64_record_owners(program, shape->structure, source, true);
        }
        return true;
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
