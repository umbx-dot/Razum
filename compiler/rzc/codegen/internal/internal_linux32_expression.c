#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "checking/checking.h"

static bool linux32_boolean(InternalProgram *program, const Expression *value) {
    int is_false = internal_label(program);
    int done = internal_label(program);
    if (!internal_branch_false(program, value, is_false)) {
        return false;
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, is_false, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    return true;
}

bool internal_linux32_expression(InternalProgram *program, const Expression *value) {
    if (!internal_linux32_scalar(value->type)) {
        return false;
    }
    if (internal_constant(value)) {
        const Expression *folded = fold_constant(value, program->cpu);
        if (folded != NULL && folded->kind == EXPRESSION_INT) {
            uint32_t bits = (uint32_t)folded->int_literal.value;
            internal_instruction(program, bits == 0 ? ENCODER_ZERO_REG32 : ENCODER_MOV_IMM, ENCODER_RAX, bits);
            return true;
        }
    }
    switch (value->kind) {
        case EXPRESSION_STRING: {
            int offset = internal_string_data(program, value->string.bytes, value->string.length);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        case EXPRESSION_NEW:
            return internal_linux32_allocate(program, value, false);
        case EXPRESSION_ADDRESS:
            return internal_linux32_place(program, value->unary.operand);
        case EXPRESSION_INDEX:
        case EXPRESSION_DEREF:
            return internal_linux32_index(program, value, NULL, OP_ASSIGN);
        case EXPRESSION_FIELD: {
            if (!value->field.is_length || value->field.base->type != TYPE_ARRAY) {
                return false;
            }
            const Expression *base = value->field.base;
            if (base->shape->count >= 0) {
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)base->shape->count);
            } else if (base->kind == EXPRESSION_NAME && base->name.symbol->length_label != NULL) {
                int offset = internal_local(program, base->name.symbol);
                if (offset < 0) {
                    return false;
                }
                internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset + 4);
            } else if (internal_linux32_array(program, base)) {
                internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
            } else {
                return false;
            }
            return true;
        }
        case EXPRESSION_CALL:
            return internal_linux32_call(program, value);
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            if (symbol->kind == SYMBOL_GLOBAL) {
                int width = internal_linux32_width(symbol->type);
                int sign = is_integer(symbol->type) && type_info(symbol->type)->is_signed ? 1 : 0;
                if (width <= 0 || !internal_linux32_global(program, symbol)) {
                    return false;
                }
                internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
                return true;
            }
            int offset = internal_local(program, symbol);
            if (offset < 0) {
                return false;
            }
            int width = internal_linux32_width(symbol->type);
            if (width < 4 && (symbol->address_taken || symbol->reference_exposed)) {
                int bias = internal_linux32_bias(program->cpu, symbol->type);
                int sign = is_integer(symbol->type) && type_info(symbol->type)->is_signed ? 1 : 0;
                internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + bias));
                internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
                return true;
            }
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
            if (value->name.moves_owner) {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)offset);
            }
            return true;
        }
        case EXPRESSION_CAST:
            return internal_linux32_value(program, value->cast.operand, value->type);
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_linux32_value(program, value->conditional.when_true, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_linux32_value(program, value->conditional.when_false, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        case EXPRESSION_UNARY: {
            if (value->unary.operator == OP_NOT) {
                return linux32_boolean(program, value);
            }
            if (value->unary.operator == OP_BIT_NOT) {
                if (!is_integer(value->type) || type_info(value->type)->size > 4 ||
                    !internal_linux32_value(program, value->unary.operand, value->type)) {
                    return false;
                }
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
                internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_XOR, 0);
                internal_linux32_narrow(program, value->type);
                return true;
            }
            if (value->unary.operator != OP_NEGATE || !is_integer(value->type) || type_info(value->type)->size > 4 ||
                !internal_linux32_value(program, value->unary.operand, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
            if (!internal_arithmetic(program, OP_SUBTRACT, value->type)) {
                return false;
            }
            internal_linux32_narrow(program, value->type);
            return true;
        }
        case EXPRESSION_BINARY: {
            Operator op = value->binary.operator;
            if (op == OP_AND || op == OP_OR || internal_condition(op) >= 0) {
                return linux32_boolean(program, value);
            }
            ValueType type = value->binary.operation;
            bool bool_bit = type == TYPE_BOOL && (op == OP_BIT_AND || op == OP_BIT_OR || op == OP_BIT_XOR);
            if ((!bool_bit && (!is_integer(type) || type_info(type)->size > 4)) ||
                !internal_pair(program, value->binary.left, value->binary.right, type) ||
                !internal_arithmetic(program, op, type)) {
                return false;
            }
            internal_linux32_narrow(program, value->type);
            return true;
        }
        default:
            return false;
    }
}
#endif
