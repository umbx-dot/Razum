#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include <limits.h>
#include <string.h>

#include "common/arena.h"

static bool contains_string(const Shape *shape) {
    if (shape == NULL) {
        return false;
    }
    if (shape->kind == TYPE_STRING) {
        return true;
    }
    if (shape->kind == TYPE_ARRAY) {
        return !managed_array(shape) && contains_string(shape->element);
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            if (contains_string(LIST_AT(shape->structure->fields, Field, index)->shape)) {
                return true;
            }
        }
    }
    return false;
}

static bool write_global_value(InternalProgram *program, char *data, uint32_t site, const Shape *shape, const Expression *value) {
    if (shape->kind == TYPE_STRING && (value == NULL || value->kind == EXPRESSION_STRING)) {
        int literal = internal_string_data(program, value == NULL ? "" : value->string.bytes,
                                           value == NULL ? 0 : value->string.length);
        if (literal < 0) {
            return false;
        }
        uint64_t fixup = ((uint64_t)(uint32_t)literal << 32) | site;
        text_append_bytes(&program->arm64_pointer_fixups, (const char *)&fixup, sizeof fixup);
        return true;
    }
    if (shape->kind == TYPE_FUNCTION && value != NULL && value->kind == EXPRESSION_FUNCTION) {
        if (value->function_value == NULL || value->function_value->body == NULL ||
            value->function_value->extern_dll != NULL) {
            return false;
        }
        uint32_t label = (uint32_t)internal_function_label(program, value->function_value);
        uint64_t fixup = ((uint64_t)(0x80000000U | label) << 32) | site;
        text_append_bytes(&program->arm64_pointer_fixups, (const char *)&fixup, sizeof fixup);
        return true;
    }
    if (shape->kind == TYPE_ARRAY && value == NULL && contains_string(shape)) {
        int width = internal_linux32_storage(shape->element);
        for (int index = 0; index < shape->count; index++) {
            if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width), shape->element, NULL)) {
                return false;
            }
        }
        return true;
    }
    if (shape->kind == TYPE_STRUCT && value == NULL && contains_string(shape)) {
        for (int index = 0; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            int field_offset = internal_linux32_field_offset(shape->structure, field);
            if (contains_string(field->shape) &&
                !write_global_value(program, data + field_offset, site + (uint32_t)field_offset, field->shape, NULL)) {
                return false;
            }
        }
        return true;
    }
    if (value == NULL) {
        return true;
    }
    if (is_floating(shape->kind) && (value->kind == EXPRESSION_DOUBLE || value->kind == EXPRESSION_INT)) {
        double number = value->kind == EXPRESSION_DOUBLE ? value->double_literal :
                        (value->type == TYPE_ULONG ? (double)(uint64_t)value->int_literal.value :
                                                     (double)value->int_literal.value);
        int width = shape->kind == TYPE_FLOAT ? 4 : 8;
        uint64_t bits = 0;
        if (width == 4) {
            float narrow = (float)number;
            uint32_t raw = 0;
            memcpy(&raw, &narrow, sizeof raw);
            bits = raw;
        } else {
            memcpy(&bits, &number, sizeof bits);
        }
        bool big = internal_linux32_big_endian(program->cpu);
        for (int index = 0; index < width; index++) {
            int dest = big ? width - 1 - index : index;
            data[dest] = (char)(bits >> (index * 8));
        }
        return true;
    }
    if (internal_linux32_scalar(shape->kind) && value->kind == EXPRESSION_INT) {
        int width = internal_linux32_width(shape->kind);
        uint64_t bits = (uint64_t)value->int_literal.value;
        bool big = internal_linux32_big_endian(program->cpu);
        for (int index = 0; index < width; index++) {
            int dest = big ? width - 1 - index : index;
            data[dest] = (char)(bits >> (index * 8));
        }
        return true;
    }
    if (shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR && value->kind == EXPRESSION_STRING) {
        if (value->string.length > (size_t)shape->count) {
            return false;
        }
        memcpy(data, value->string.bytes, value->string.length);
        return true;
    }
    if (shape->kind == TYPE_ARRAY && value->kind == EXPRESSION_LIST) {
        int width = internal_linux32_storage(shape->element);
        if (value->list.count > shape->count) {
            return false;
        }
        for (int index = 0; index < value->list.count; index++) {
            if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width),
                                    shape->element, LIST_AT(value->list, Expression, index))) {
                return false;
            }
        }
        if (contains_string(shape->element)) {
            for (int index = value->list.count; index < shape->count; index++) {
                if (!write_global_value(program, data + index * width, site + (uint32_t)(index * width),
                                        shape->element, NULL)) {
                    return false;
                }
            }
        }
        return true;
    }
    if (shape->kind == TYPE_STRUCT && value->kind == EXPRESSION_LIST) {
        if (value->list.count > shape->structure->fields.count) {
            return false;
        }
        for (int index = 0; index < value->list.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            int field_offset = internal_linux32_field_offset(shape->structure, field);
            if (!write_global_value(program, data + field_offset, site + (uint32_t)field_offset,
                                    field->shape, LIST_AT(value->list, Expression, index))) {
                return false;
            }
        }
        for (int index = value->list.count; index < shape->structure->fields.count; index++) {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            int field_offset = internal_linux32_field_offset(shape->structure, field);
            if (contains_string(field->shape) &&
                !write_global_value(program, data + field_offset, site + (uint32_t)field_offset, field->shape, NULL)) {
                return false;
            }
        }
        return true;
    }
    return false;
}

const InternalGlobal *internal_linux32_global_slot(InternalProgram *program, const Symbol *symbol) {
    if (symbol == NULL || symbol->kind != SYMBOL_GLOBAL || symbol->global == NULL) {
        return NULL;
    }
    for (int index = 0; index < program->globals.count; index++) {
        const InternalGlobal *global = LIST_AT(program->globals, InternalGlobal, index);
        if (global->symbol == symbol) {
            return global;
        }
    }
    const GlobalVariable *source = symbol->global;
    if (pointer_mode(source->shape) != POINTER_RAW || owned_record(source->shape)) {
        return NULL;
    }
    int bytes = internal_linux32_storage(source->shape);
    bool zero_fill = source->initial == NULL && !contains_string(source->shape);
    size_t length = zero_fill ? program->arm64_zero_fill : program->writable.length;
    if (bytes < 0 || bytes > INT_MAX - 16 || length > (size_t)(INT_MAX - bytes - 16)) {
        return NULL;
    }
    size_t alignment = (size_t)internal_linux32_alignment(source->shape);
    if (alignment == 0) {
        alignment = 1;
    }
    size_t padding = (0 - length) & (alignment - 1);
    size_t size = bytes == 0 ? 1 : (size_t)bytes;
    if (zero_fill) {
        program->arm64_zero_fill += size + padding;
    } else {
        char *data = arena_alloc(size + padding);
        if (!write_global_value(program, data + padding, (uint32_t)(length + padding), source->shape, source->initial)) {
            return NULL;
        }
        text_append_bytes(&program->writable, data, size + padding);
    }
    InternalGlobal *global = arena_alloc(sizeof *global);
    *global = (InternalGlobal){.symbol = symbol, .offset = (uint32_t)(length + padding), .zero_fill = zero_fill};
    list_push(&program->globals, global);
    return global;
}

bool internal_linux32_global(InternalProgram *program, const Symbol *symbol) {
    const InternalGlobal *global = internal_linux32_global_slot(program, symbol);
    if (global == NULL) {
        return false;
    }
    internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill ? 2U : 1U);
    return true;
}
#endif
