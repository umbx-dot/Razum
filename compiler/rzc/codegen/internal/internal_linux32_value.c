#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_narrow(InternalProgram *program, ValueType type) {
    if (is_integer(type) && type_info(type)->size < 4) {
        const TypeInfo *info = type_info(type);
        internal_instruction(program, ENCODER_LINUX_NARROW, info->is_signed ? 1 : 0, (uint32_t)info->size);
    }
}

bool internal_linux32_value(InternalProgram *program, const Expression *value, ValueType type) {
    if ((type == TYPE_POINTER || type == TYPE_STRING) && value->type == TYPE_ARRAY) {
        return internal_linux32_array(program, value);
    }
    if (!internal_linux32_scalar(type)) {
        return false;
    }
    if (value->kind == EXPRESSION_INT) {
        if (internal_linux32_wide(type)) {
            uint64_t raw = (uint64_t)value->int_literal.value;
            uint32_t lo = (uint32_t)raw;
            uint32_t hi = (uint32_t)(raw >> 32);
            internal_instruction(program, lo == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, lo);
            internal_instruction(program, hi == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RCX, hi);
            return true;
        }
        uint32_t bits = (uint32_t)value->int_literal.value;
        if (type == TYPE_BOOL) {
            bits = value->int_literal.value != 0 ? 1U : 0U;
        } else if (is_integer(type) && type_info(type)->size < 4) {
            const TypeInfo *info = type_info(type);
            if (info->size == 1) {
                bits = info->is_signed ? (uint32_t)(int32_t)(int8_t)bits : (bits & 0xffU);
            } else {
                bits = info->is_signed ? (uint32_t)(int32_t)(int16_t)bits : (bits & 0xffffU);
            }
        }
        internal_instruction(program, bits == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, bits);
        return true;
    }
    if (!internal_linux32_expression(program, value)) {
        return false;
    }
    if (internal_linux32_wide(type)) {
        if (!internal_linux32_wide(value->type)) {
            if (is_integer(value->type) && type_info(value->type)->is_signed) {
                internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 31);
                internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_SAR, 0);
                internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
                internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
            } else {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
            }
        }
        return true;
    }
    if (type == TYPE_BOOL && value->type != TYPE_BOOL) {
        if (internal_linux32_wide(value->type)) {
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_OR, 0);
        }
        int done = internal_label(program);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    if (is_integer(type) && type_info(type)->size < 4 && type != value->type) {
        internal_linux32_narrow(program, type);
    }
    return true;
}
#endif
