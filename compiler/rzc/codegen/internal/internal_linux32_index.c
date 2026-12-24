#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "codegen/codegen.h"

bool internal_linux32_index(InternalProgram *program, const Expression *access, const Expression *value, Operator op) {
    if (access->kind != EXPRESSION_INDEX || access->index.base->type == TYPE_STRING ||
        access->index.base->type == TYPE_POINTER ||
        access->index.base->kind != EXPRESSION_NAME || access->index.base->name.symbol->kind == SYMBOL_GLOBAL ||
        access->index.base->name.symbol->is_reference || !internal_linux32_element(access->shape) ||
        internal_linux32_width(access->type) != 4 || internal_linux32_wide(access->index.index->type) ||
        (is_floating(access->type) && value != NULL && op != OP_ASSIGN)) {
        return internal_linux32_indirect(program, access, value, op);
    }
    const Expression *base = access->index.base;
    const Expression *index = access->index.index;
    if (base->kind != EXPRESSION_NAME || base->type != TYPE_ARRAY || base->shape->count <= 0 ||
        !internal_linux32_element(base->shape->element) || base->name.symbol->kind != SYMBOL_LOCAL ||
        !is_integer(index->type) || type_info(index->type)->size > 4) {
        return false;
    }
    int offset = internal_local(program, base->name.symbol);
    if (offset < 0 || program->spills >= 31) {
        return false;
    }
    if (offset > 2028) {
        return internal_linux32_indirect(program, access, value, op);
    }
    if (index->kind == EXPRESSION_INT && index->int_literal.value >= 0 && index->int_literal.value < base->shape->count) {
        uint32_t slot = (uint32_t)offset + 4 * (uint32_t)index->int_literal.value;
        if (value == NULL) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, slot);
            return true;
        }
        if (!internal_linux32_value(program, value, access->type)) {
            return false;
        }
        if (op != OP_ASSIGN) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, slot);
            if (!internal_arithmetic(program, op, access->type)) {
                return false;
            }
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, slot);
        return true;
    }
    if (value != NULL) {
        if (!internal_linux32_value(program, value, access->type)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
    }
    if (!internal_linux32_expression(program, index)) {
        return false;
    }
    if (!index_range_covers(program->index_range, access)) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)base->shape->count);
        internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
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
        if (!internal_arithmetic(program, op, access->type)) {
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
