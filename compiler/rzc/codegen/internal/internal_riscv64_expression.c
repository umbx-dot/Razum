#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include "checking/checking.h"

static bool riscv64_logical(InternalProgram *program, const Expression *value) {
    bool either = value->binary.operator == OP_OR;
    if (!internal_riscv64_expression(program, value->binary.left)) {
        return false;
    }
    int constant = internal_label(program);
    int done = internal_label(program);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, constant, either ? ENCODER_NOT_EQUAL : ENCODER_EQUAL);
    if (!internal_riscv64_value(program, value->binary.right, TYPE_BOOL)) {
        return false;
    }
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, constant, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, either ? 1 : 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    return true;
}

bool internal_riscv64_expression(InternalProgram *program, const Expression *value) {
    if (!internal_riscv64_scalar(value->type)) {
        return false;
    }
    if (internal_constant(value)) {
        const Expression *folded = fold_constant(value, program->cpu);
        if (folded != NULL && folded->kind == EXPRESSION_INT) {
            int64_t number = folded->int_literal.value;
            if (internal_riscv64_register64(value->type) && number != (int32_t)number) {
                internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RAX, (uint32_t)number,
                                           (uint32_t)((uint64_t)number >> 32));
            } else {
                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)number);
            }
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
        case EXPRESSION_NAME: {
            const Symbol *symbol = value->name.symbol;
            if (symbol->kind == SYMBOL_GLOBAL) {
                if (!internal_riscv64_global(program, symbol)) {
                    return false;
                }
                internal_riscv64_memory(program, true, ENCODER_RAX, ENCODER_RAX, value->type);
                return true;
            }
            int offset = internal_local(program, symbol);
            if (offset < 0) {
                return false;
            }
            internal_instruction(program, internal_riscv64_register64(value->type) ? ENCODER_RISCV64_LOAD_STACK64 : ENCODER_LOAD_STACK32,
                                 ENCODER_RAX, (uint32_t)offset);
            if (value->name.moves_owner) {
                internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_ZERO, (uint32_t)offset);
            }
            return true;
        }
        case EXPRESSION_FUNCTION:
            if (value->function_value->body == NULL || value->function_value->extern_dll != NULL) {
                return false;
            }
            internal_instruction(program, ENCODER_RISCV64_CODE_ADDRESS, ENCODER_RAX,
                                 (uint32_t)internal_function_label(program, value->function_value));
            return true;
        case EXPRESSION_NEW:
            return internal_riscv64_allocate(program, value, false);
        case EXPRESSION_CALL:
            if (value->call.map_keys != NULL) {
                return internal_riscv64_map(program, value);
            }
            return internal_riscv64_call(program, value);
        case EXPRESSION_ADDRESS:
            return internal_riscv64_place(program, value->unary.operand);
        case EXPRESSION_FIELD:
            if (value->field.is_length) {
                return internal_riscv64_array_length(program, value->field.base, ENCODER_RAX);
            }
            if (!internal_riscv64_place(program, value)) {
                return false;
            }
            internal_riscv64_memory(program, true, ENCODER_RAX, ENCODER_RAX, value->type);
            return true;
        case EXPRESSION_DEREF:
        case EXPRESSION_INDEX: {
            int offset = value->kind == EXPRESSION_INDEX ? internal_riscv64_index_slot(program, value) : -1;
            if (offset >= 0) {
                internal_riscv64_stack_value(program, true, ENCODER_RAX, offset, value->type);
                return true;
            }
            if (!internal_riscv64_place(program, value)) {
                return false;
            }
            internal_riscv64_memory(program, true, ENCODER_RAX, ENCODER_RAX, value->type);
            return true;
        }
        case EXPRESSION_CAST:
            return internal_riscv64_value(program, value->cast.operand, value->type);
        case EXPRESSION_CONDITIONAL: {
            int otherwise = internal_label(program);
            int done = internal_label(program);
            if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
                !internal_riscv64_value(program, value->conditional.when_true, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_JUMP, done, 0);
            internal_instruction(program, ENCODER_LABEL, otherwise, 0);
            if (!internal_riscv64_value(program, value->conditional.when_false, value->type)) {
                return false;
            }
            internal_instruction(program, ENCODER_LABEL, done, 0);
            return true;
        }
        case EXPRESSION_BINARY: {
            Operator op = value->binary.operator;
            if (is_floating(value->binary.operation)) {
                return internal_riscv64_float_binary(program, value);
            }
            if (op == OP_AND || op == OP_OR) {
                return riscv64_logical(program, value);
            }
            ValueType type = value->binary.operation;
            if (type == TYPE_STRING || (type == TYPE_POINTER && internal_condition(op) < 0)) {
                return false;
            }
            if ((op == OP_EQUAL || op == OP_NOT_EQUAL) && value->binary.left->type == TYPE_BOOL && value->binary.right->type == TYPE_BOOL) {
                type = TYPE_BOOL;
            }
            const Expression *right = value->binary.right;
            if (program->optimize && right->kind == EXPRESSION_INT && internal_condition(op) < 0) {
                int64_t rval = right->int_literal.value;
                bool wide = internal_riscv64_wide(type);
                bool uns = is_integer(type) && !type_info(type)->is_signed;
                int max_shift = wide ? 63 : 31;
                bool is_identity = ((op == OP_ADD || op == OP_SUBTRACT || op == OP_BIT_OR || op == OP_BIT_XOR ||
                                     op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT) && rval == 0) ||
                                   ((op == OP_MULTIPLY || op == OP_DIVIDE) && rval == 1);
                if (is_identity) {
                    if (!internal_riscv64_value(program, value->binary.left, type)) {
                        return false;
                    }
                    if (is_integer(value->type) && type_info(value->type)->size < 4) {
                        internal_riscv64_narrow(program, value->type);
                    }
                    return true;
                }
                if (wide && op == OP_ADD && rval >= -2048 && rval <= 2047) {
                    if (!internal_riscv64_value(program, value->binary.left, type)) {
                        return false;
                    }
                    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, (uint32_t)(int32_t)rval);
                    return true;
                }
                if (wide && op == OP_SUBTRACT && rval >= -2047 && rval <= 2048) {
                    if (!internal_riscv64_value(program, value->binary.left, type)) {
                        return false;
                    }
                    internal_instruction(program, ENCODER_RISCV64_ADD_IMM, ENCODER_RAX, (uint32_t)(int32_t)(-rval));
                    return true;
                }
                if (rval > 1 && ((uint64_t)rval & ((uint64_t)rval - 1u)) == 0u) {
                    int shift = 0;
                    uint64_t tmp = (uint64_t)rval;
                    while (tmp > 1u) {
                        tmp >>= 1;
                        shift++;
                    }
                    if (shift >= 1 && shift <= max_shift) {
                        Operator alt = op;
                        uint64_t imm = (uint64_t)shift;
                        if (op == OP_MULTIPLY) {
                            alt = OP_SHIFT_LEFT;
                        } else if (op == OP_DIVIDE && uns) {
                            alt = OP_SHIFT_RIGHT;
                        } else if (op == OP_REMAINDER && uns) {
                            alt = OP_BIT_AND;
                            imm = (uint64_t)rval - 1u;
                        }
                        if (alt != op) {
                            if (!internal_riscv64_value(program, value->binary.left, type)) {
                                return false;
                            }
                            internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
                            if (imm > 0x7fffffffu) {
                                internal_instruction_extra(program, ENCODER_MOV_LITERAL, ENCODER_RAX,
                                                           (uint32_t)imm, (uint32_t)(imm >> 32));
                            } else {
                                internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, (uint32_t)imm);
                            }
                            if (!internal_arithmetic(program, alt, type)) {
                                return false;
                            }
                            if (is_integer(value->type) && type_info(value->type)->size < 4) {
                                internal_riscv64_narrow(program, value->type);
                            }
                            return true;
                        }
                    }
                }
            }
            if (!internal_pair(program, value->binary.left, value->binary.right, type) || !internal_arithmetic(program, op, type)) {
                return false;
            }
            if (is_integer(value->type) && type_info(value->type)->size < 4) {
                internal_riscv64_narrow(program, value->type);
            }
            return true;
        }
        case EXPRESSION_UNARY: {
            Operator op = value->unary.operator;
            const Expression *operand = value->unary.operand;
            if (!internal_riscv64_expression(program, operand)) {
                return false;
            }
            switch (op) {
                case OP_BIT_NOT:
                    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX);
                    op = OP_BIT_XOR;
                    break;
                case OP_NOT:
                case OP_NEGATE:
                    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
                    op = op == OP_NOT ? OP_EQUAL : OP_SUBTRACT;
                    break;
                default:
                    return false;
            }
            if (!internal_arithmetic(program, op, operand->type)) {
                return false;
            }
            if (is_integer(value->type) && type_info(value->type)->size < 4) {
                internal_riscv64_narrow(program, value->type);
            }
            return true;
        }
        default:
            return false;
    }
}
#endif
