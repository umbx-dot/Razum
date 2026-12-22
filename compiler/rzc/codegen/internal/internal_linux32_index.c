#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "codegen/codegen.h"

static void check_index(InternalProgram *program, int count) {
    if (program->bounds_fault_label == 0) {
        program->bounds_fault_label = internal_label(program);
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)count);
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, ENCODER_BELOW_EQUAL);
}

bool internal_linux32_index(InternalProgram *program, const Expression *access, const Expression *value, Operator op) {
    const Expression *base = access->index.base;
    const Expression *index = access->index.index;
    if (base->kind != EXPRESSION_NAME || base->type != TYPE_ARRAY || base->shape->count <= 0 ||
        base->shape->element->kind != TYPE_INT || base->name.symbol->kind != SYMBOL_LOCAL || index->type != TYPE_INT) {
        return false;
    }
    int offset = internal_local(program, base->name.symbol);
    if (offset < 0 || program->spills >= 31) {
        return false;
    }
    if (index->kind == EXPRESSION_INT && index->int_literal.value >= 0 && index->int_literal.value < base->shape->count) {
        uint32_t slot = (uint32_t)offset + 4 * (uint32_t)index->int_literal.value;
        if (value == NULL) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, slot);
            return true;
        }
        if (!internal_expression(program, value)) {
            return false;
        }
        if (op != OP_ASSIGN) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, slot);
            if (!internal_arithmetic(program, op, TYPE_INT)) {
                return false;
            }
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, slot);
        return true;
    }
    if (value != NULL) {
        if (!internal_expression(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    if (!internal_expression(program, index)) {
        return false;
    }
    if (!index_range_covers(program->index_range, access)) {
        check_index(program, base->shape->count);
    }
    if (value == NULL) {
        internal_instruction(program, ENCODER_LINUX_INDEX_LOAD, 0, (uint32_t)offset);
        return true;
    }
    program->spills--;
    if (op == OP_ASSIGN) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    } else {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_INDEX_LOAD, 0, (uint32_t)offset + 16);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        if (!internal_arithmetic(program, op, TYPE_INT)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    }
    internal_instruction(program, ENCODER_LINUX_INDEX_STORE, 0, (uint32_t)offset);
    return true;
}
#endif
