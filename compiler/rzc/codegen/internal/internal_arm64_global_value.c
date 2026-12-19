#include "codegen/internal/internal.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
#include <string.h>

#include "codegen/codegen.h"

bool internal_arm64_global_value(InternalProgram *program, char *data, uint32_t site, const Shape *shape, const Expression *value) {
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
    if (value != NULL && value->kind == EXPRESSION_FUNCTION) {
        const Function *function = value->function_value;
        if (function->body == NULL || function->extern_dll != NULL) {
            return false;
        }
        uint32_t label = (uint32_t)internal_function_label(program, function) | UINT32_C(0x80000000);
        uint64_t fixup = ((uint64_t)label << 32) | site;
        text_append_bytes(&program->arm64_pointer_fixups, (const char *)&fixup, sizeof fixup);
        return true;
    }
    if (value == NULL) {
        return true;
    }
    bool real = is_floating(shape->kind);
    bool scalar = is_integer(shape->kind) || real || shape->kind == TYPE_BOOL || shape->kind == TYPE_POINTER ||
                  shape->kind == TYPE_FUNCTION || shape->kind == TYPE_STRING;
    if (scalar && (value->kind == EXPRESSION_INT || (real && value->kind == EXPRESSION_DOUBLE))) {
        uint64_t bits;
        if (real) {
            double number = value->kind == EXPRESSION_DOUBLE ? value->double_literal : (double)value->int_literal.value;
            if (shape->kind == TYPE_FLOAT) {
                float single = (float)number;
                uint32_t single_bits;
                memcpy(&single_bits, &single, sizeof single_bits);
                bits = single_bits;
            } else {
                bits = double_bits(number);
            }
        } else {
            bits = (uint64_t)value->int_literal.value;
        }
        for (int index = 0; index < type_info(shape->kind)->size; index++) {
            data[index] = (char)(bits >> (index * 8));
        }
        return true;
    }
    if (shape->kind == TYPE_ARRAY && shape->element->kind == TYPE_CHAR && value->kind == EXPRESSION_STRING) {
        memcpy(data, value->string.bytes, value->string.length);
        return true;
    }
    if (value->kind != EXPRESSION_LIST || !is_aggregate(shape->kind)) {
        return false;
    }
    for (int index = 0; index < value->list.count; index++) {
        const Shape *member;
        int offset;
        if (shape->kind == TYPE_ARRAY) {
            member = shape->element;
            offset = index * shape_size(member);
        } else {
            const Field *field = LIST_AT(shape->structure->fields, Field, index);
            member = field->shape;
            offset = field->offset;
        }
        if (!internal_arm64_global_value(program, data + offset, site + (uint32_t)offset,
                                         member, LIST_AT(value->list, Expression, index))) {
            return false;
        }
    }
    return true;
}
#endif
