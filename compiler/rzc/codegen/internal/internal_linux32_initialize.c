#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
static bool has_string(const Shape *shape) {
    if (shape == NULL) {
        return false;
    }
    if (shape->kind == TYPE_STRING) {
        return true;
    }
    if (shape->kind == TYPE_ARRAY) {
        return !managed_array(shape) && has_string(shape->element);
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            if (has_string(LIST_AT(shape->structure->fields, Field, index)->shape)) {
                return true;
            }
        }
    }
    return false;
}

static bool fill_strings(InternalProgram *program, const Shape *shape, int offset) {
    if (!has_string(shape)) {
        return true;
    }
    if (shape->kind == TYPE_STRING) {
        int empty = internal_string_data(program, "", 0);
        if (empty < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)empty);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
        return true;
    }
    if (shape->kind == TYPE_ARRAY) {
        int width = internal_linux32_storage(shape->element);
        for (int index = 0; index < shape->count; index++) {
            if (!fill_strings(program, shape->element, offset + index * width)) {
                return false;
            }
        }
        return true;
    }
    for (int index = 0; index < shape->structure->fields.count; index++) {
        const Field *field = LIST_AT(shape->structure->fields, Field, index);
        int field_offset = internal_linux32_field_offset(shape->structure, field);
        if (!fill_strings(program, field->shape, offset + field_offset)) {
            return false;
        }
    }
    return true;
}

bool internal_linux32_initialize(InternalProgram *program, const Shape *shape, int offset, const Expression *value) {
    if (managed_array(shape) && value != NULL) {
        if (!internal_linux32_array(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)offset + 4);
        return true;
    }
    int size = internal_linux32_storage(shape);
    if (offset < 0 || size < 0) {
        return false;
    }
    if (value == NULL) {
        internal_linux32_clear(program, offset, size);
        return fill_strings(program, shape, offset);
    }
    if (!is_aggregate(shape->kind)) {
        if (!internal_linux32_value(program, value, shape->kind)) {
            return false;
        }
        if (internal_linux32_wide(shape->kind)) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX,
                                 (uint32_t)(offset + internal_linux32_lo(program->cpu)));
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX,
                                 (uint32_t)(offset + internal_linux32_hi(program->cpu)));
            return true;
        }
        int width = internal_linux32_width(shape->kind);
        if (width == 4) {
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)width);
        return true;
    }
    if (value->kind == EXPRESSION_STRING && shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR) {
        int length = (int)value->string.length;
        int literal = internal_string_data(program, value->string.bytes, value->string.length);
        if (literal < 0 || length > size) {
            return false;
        }
        if (size > length) {
            internal_linux32_clear(program, offset + length, size - length);
        }
        if (length > 0) {
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RCX, (uint32_t)literal);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
            internal_linux32_copy(program, length, false);
        }
        return true;
    }
    if (value->kind != EXPRESSION_LIST) {
        bool moves = owned_record(shape);
        if (moves && value->kind == EXPRESSION_CALL) {
            return internal_linux32_call_into(program, value, offset, false);
        }
        int source = moves && value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
        if ((moves && source < 0) || !internal_linux32_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_linux32_copy(program, size, (offset & 3) == 0 && internal_linux32_alignment(shape) >= 4);
        if (moves) {
            internal_linux32_record_owners(program, shape->structure, source, true);
        }
        return true;
    }
    int count = value->list.count;
    if (shape->kind == TYPE_ARRAY) {
        int width = internal_linux32_storage(shape->element);
        if (count > shape->count) {
            return false;
        }
        for (int index = 0; index < count; index++) {
            if (!internal_linux32_initialize(program, shape->element, offset + index * width,
                                             LIST_AT(value->list, Expression, index))) {
                return false;
            }
        }
        if (count < shape->count) {
            internal_linux32_clear(program, offset + count * width, size - count * width);
            if (has_string(shape->element)) {
                for (int index = count; index < shape->count; index++) {
                    if (!fill_strings(program, shape->element, offset + index * width)) {
                        return false;
                    }
                }
            }
        }
        return true;
    }
    if (count > shape->structure->fields.count) {
        return false;
    }
    if (count < shape->structure->fields.count) {
        internal_linux32_clear(program, offset, size);
    }
    for (int index = 0; index < count; index++) {
        const Field *field = LIST_AT(shape->structure->fields, Field, index);
        int field_offset = internal_linux32_field_offset(shape->structure, field);
        if (!internal_linux32_initialize(program, field->shape, offset + field_offset,
                                         LIST_AT(value->list, Expression, index))) {
            return false;
        }
    }
    for (int index = count; index < shape->structure->fields.count; index++) {
        const Field *field = LIST_AT(shape->structure->fields, Field, index);
        int field_offset = internal_linux32_field_offset(shape->structure, field);
        if (!fill_strings(program, field->shape, offset + field_offset)) {
            return false;
        }
    }
    return true;
}
#endif
