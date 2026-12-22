#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "codegen/codegen.h"

bool internal_linux32_place(InternalProgram *program, const Expression *place) {
    if (place->type != TYPE_INT) {
        return false;
    }
    if (place->kind == EXPRESSION_DEREF) {
        return internal_expression(program, place->unary.operand);
    }
    if (place->kind == EXPRESSION_NAME) {
        int offset = internal_local(program, place->name.symbol);
        if (offset < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        return true;
    }
    if (place->kind != EXPRESSION_INDEX || place->index.index->type != TYPE_INT || program->spills >= 32) {
        return false;
    }
    const Expression *base = place->index.base;
    if (base->kind == EXPRESSION_NAME && base->name.symbol->length_label != NULL) {
        if (!internal_expression(program, place->index.index)) {
            return false;
        }
        int offset = internal_local(program, base->name.symbol);
        if (offset < 0) {
            return false;
        }
        if (!index_range_covers(program->index_range, place)) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset + 4);
            internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        }
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, (uint32_t)offset);
    } else {
        if (!internal_linux32_array(program, base)) {
            return false;
        }
        internal_linux32_save(program, true);
        if (!internal_expression(program, place->index.index)) {
            return false;
        }
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        program->spills--;
    }
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    return true;
}

bool internal_linux32_indirect(InternalProgram *program, const Expression *place, const Expression *value, Operator op) {
    if (program->spills >= 31) {
        return false;
    }
    if (value != NULL) {
        if (!internal_expression(program, value)) {
            return false;
        }
        internal_linux32_save(program, false);
    }
    if (!internal_linux32_place(program, place)) {
        return false;
    }
    if (value == NULL) {
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        return true;
    }
    if (op == OP_ASSIGN) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    } else {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        if (!internal_arithmetic(program, op, TYPE_INT)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    }
    program->spills--;
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    return true;
}
#endif
