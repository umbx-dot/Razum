#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "checking/checking.h"

void internal_linux32_narrow(InternalProgram *program, ValueType type) {
    if (is_integer(type) && type_info(type)->size < 4) {
        const TypeInfo *info = type_info(type);
        internal_instruction(program, ENCODER_LINUX_NARROW, info->is_signed ? 1 : 0, (uint32_t)info->size);
    }
}

static void extend_to_64(InternalProgram *program, ValueType from) {
    if (internal_linux32_wide(from)) {
        return;
    }
    if (is_integer(from) && type_info(from)->is_signed) {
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

bool internal_linux32_value(InternalProgram *program, const Expression *value, ValueType type) {
    if ((type == TYPE_POINTER || type == TYPE_STRING) && value->type == TYPE_ARRAY) {
        return internal_linux32_array(program, value);
    }
    if (!internal_linux32_scalar(type)) {
        return false;
    }
    if (value->kind == EXPRESSION_DOUBLE && is_floating(type)) {
        internal_linux32_float_literal(program, value->double_literal, type == TYPE_FLOAT);
        return true;
    }
    if (value->kind == EXPRESSION_INT) {
        if (is_floating(type)) {
            double number = value->type == TYPE_ULONG ? (double)(uint64_t)value->int_literal.value :
                                                        (double)value->int_literal.value;
            internal_linux32_float_literal(program, number, type == TYPE_FLOAT);
            return true;
        }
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
    if (is_floating(type) && is_floating(value->type)) {
        if (value->kind == EXPRESSION_BINARY && internal_condition(value->binary.operator) < 0 &&
            value->binary.operator != OP_AND && value->binary.operator != OP_OR) {
            if (program->spills >= 31 || !internal_linux32_value(program, value->binary.left, TYPE_DOUBLE)) {
                return false;
            }
            internal_linux32_push_wide(program);
            if (!internal_linux32_value(program, value->binary.right, TYPE_DOUBLE)) {
                program->spills--;
                return false;
            }
            return internal_linux32_float_apply(program, value->binary.operator, type);
        }
        if (value->kind == EXPRESSION_UNARY && value->unary.operator == OP_NEGATE) {
            if (!internal_linux32_value(program, value->unary.operand, TYPE_DOUBLE)) {
                return false;
            }
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_C(0x80000000));
            internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
            return type == TYPE_FLOAT ? internal_linux32_float_call1(program, "sf_f64_to_f32", true) : true;
        }
    }
    if (!internal_linux32_expression(program, value)) {
        return false;
    }
    if (is_floating(type)) {
        if (value->type == type) {
            return true;
        }
        if (value->type == TYPE_FLOAT && type == TYPE_DOUBLE) {
            return internal_linux32_float_call1(program, "sf_f32_to_f64", false);
        }
        if (value->type == TYPE_DOUBLE && type == TYPE_FLOAT) {
            return internal_linux32_float_call1(program, "sf_f64_to_f32", true);
        }
        bool is_signed = is_integer(value->type) && type_info(value->type)->is_signed;
        extend_to_64(program, value->type);
        if (!internal_linux32_float_call1(program, is_signed ? "sf_i64_to_f64" : "sf_u64_to_f64", true)) {
            return false;
        }
        return type == TYPE_FLOAT ? internal_linux32_float_call1(program, "sf_f64_to_f32", true) : true;
    }
    if (is_floating(value->type)) {
        if (value->type == TYPE_FLOAT && !internal_linux32_float_call1(program, "sf_f32_to_f64", false)) {
            return false;
        }
        if (type == TYPE_BOOL) {
            if (program->cpu == TARGET_CPU_ARM32HF) {
                if (program->spills >= 31) {
                    return false;
                }
                internal_linux32_push_wide(program);
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                internal_instruction(program, ENCODER_ARM32_VFP, 7, 0);
                program->spills--;
            } else {
                const Function *cmp = program->runtime_libraries == NULL ? NULL :
                                      find_function(program->runtime_libraries, "sf_cmp64");
                if (cmp == NULL || program->spills >= 31) {
                    return false;
                }
                internal_linux32_push_wide(program);
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                internal_linux32_push_wide(program);
                internal_call(program, internal_function_label(program, cmp));
                program->spills -= 2;
                internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
            }
            int done = internal_label(program);
            internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        if (!internal_linux32_float_call1(program, type == TYPE_ULONG ? "sf_f64_to_u64" : "sf_f64_to_i64", true)) {
            return false;
        }
        if (!internal_linux32_wide(type)) {
            internal_linux32_narrow(program, type);
        }
        return true;
    }
    if (internal_linux32_wide(type)) {
        extend_to_64(program, value->type);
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
