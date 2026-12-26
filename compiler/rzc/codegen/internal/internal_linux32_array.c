#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_array(InternalProgram *program, const Expression *value) {
    if (value == NULL) {
        return false;
    }
    if (value->type == TYPE_POINTER && value->shape == NULL) {
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        return true;
    }
    if (value->kind == EXPRESSION_NEW) {
        return internal_linux32_allocate(program, value, true);
    }
    if (internal_linux32_array_width(value->shape) == 0) {
        return false;
    }
    if (value->kind == EXPRESSION_CALL) {
        return value->call.is_slice || value->call.shrinks_array ?
               internal_linux32_slice(program, value) : internal_linux32_call(program, value);
    }
    if (value->kind == EXPRESSION_FIELD) {
        if (managed_array(value->shape)) {
            if (!internal_linux32_place(program, value)) {
                return false;
            }
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_PUSH, ENCODER_RCX, 0);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4);
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
            internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
            internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
            return true;
        }
        if (value->shape->count < 0 || !internal_linux32_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)value->shape->count);
        return true;
    }
    if (value->kind == EXPRESSION_INDEX) {
        if (value->shape->count < 0 || !internal_linux32_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)value->shape->count);
        return true;
    }
    if (value->kind == EXPRESSION_CONDITIONAL) {
        int otherwise = internal_label(program);
        int done = internal_label(program);
        if (!internal_branch_false(program, value->conditional.condition, otherwise) ||
            !internal_linux32_array(program, value->conditional.when_true)) {
            return false;
        }
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, otherwise, 0);
        if (!internal_linux32_array(program, value->conditional.when_false)) {
            return false;
        }
        internal_instruction(program, ENCODER_LABEL, done, 0);
        return true;
    }
    if (value->kind != EXPRESSION_NAME) {
        return false;
    }
    const Symbol *symbol = value->name.symbol;
    if (symbol->kind == SYMBOL_GLOBAL) {
        if (value->shape->count < 0 || !internal_linux32_global(program, symbol)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)value->shape->count);
        return true;
    }
    int offset = internal_local(program, symbol);
    if (offset < 0) {
        return false;
    }
    if (symbol->is_reference) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
    } else {
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
    }
    if (value->shape->count >= 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)value->shape->count);
    } else if (symbol->length_label != NULL) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset + 4);
        if (value->name.moves_owner) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset + 8);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset + 12);
            internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        }
    } else {
        return false;
    }
    return true;
}
#endif
