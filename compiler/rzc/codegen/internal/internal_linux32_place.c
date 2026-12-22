#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "codegen/codegen.h"

static void scale_index(InternalProgram *program, int width) {
    if (width == 1) {
        return;
    }
    if (width == 2 || width == 4 || width == 8) {
        if (width >= 2) {
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
        }
        if (width >= 4) {
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
        }
        if (width == 8) {
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RAX);
        }
        return;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)width);
    internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
}

static bool eval_index(InternalProgram *program, const Expression *index, bool check_wide) {
    if (!is_integer(index->type)) {
        return false;
    }
    if (!internal_linux32_expression(program, index)) {
        return false;
    }
    if (check_wide && internal_linux32_wide(index->type)) {
        if (program->bounds_fault_label == 0) {
            program->bounds_fault_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, ENCODER_NOT_EQUAL);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
    return true;
}

bool internal_linux32_place(InternalProgram *program, const Expression *place) {
    if (place == NULL || internal_linux32_storage(place->shape) < 0) {
        return false;
    }
    if (place->kind == EXPRESSION_FUNCTION) {
        return internal_linux32_expression(program, place);
    }
    if (place->kind == EXPRESSION_DEREF) {
        return internal_linux32_expression(program, place->unary.operand);
    }
    if (place->kind == EXPRESSION_FIELD) {
        const Expression *base = place->field.base;
        const Field *field = place->field.field;
        if (field == NULL || base == NULL || base->shape == NULL) {
            return false;
        }
        const StructType *structure = base->type == TYPE_POINTER ?
                                      (base->shape->element != NULL ? base->shape->element->structure : NULL) :
                                      base->shape->structure;
        int field_offset = internal_linux32_field_offset(structure, field);
        if (field_offset < 0 ||
            !(base->type == TYPE_POINTER ? internal_linux32_expression(program, base) : internal_linux32_place(program, base))) {
            return false;
        }
        if (field_offset != 0) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)field_offset);
            internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        }
        return true;
    }
    if (place->kind == EXPRESSION_NAME) {
        const Symbol *symbol = place->name.symbol;
        if (symbol->kind == SYMBOL_GLOBAL) {
            return internal_linux32_global(program, symbol);
        }
        int offset = internal_local(program, symbol);
        if (offset < 0) {
            return false;
        }
        if (symbol->is_reference) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
            return true;
        }
        int bias = internal_linux32_bias(program->cpu, place->type);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)(offset + bias));
        return true;
    }
    if (place->kind != EXPRESSION_INDEX || !is_integer(place->index.index->type) || program->spills >= 32) {
        return false;
    }
    int width = internal_linux32_storage(place->shape);
    if (width <= 0) {
        return false;
    }
    const Expression *base = place->index.base;
    if (base->type == TYPE_STRING || base->type == TYPE_POINTER) {
        if (!internal_linux32_expression(program, base)) {
            return false;
        }
        internal_linux32_save(program, false);
        if (!eval_index(program, place->index.index, false)) {
            program->spills--;
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        program->spills--;
        scale_index(program, width);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (base->kind == EXPRESSION_NAME && base->name.symbol->kind == SYMBOL_GLOBAL && base->shape->count > 0) {
        if (!eval_index(program, place->index.index, !index_range_covers(program->index_range, place))) {
            return false;
        }
        if (!index_range_covers(program->index_range, place)) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)base->shape->count);
            internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        }
        scale_index(program, width);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        if (!internal_linux32_global(program, base->name.symbol)) {
            return false;
        }
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (base->kind == EXPRESSION_NAME && !base->name.symbol->is_reference && base->shape->count > 0) {
        int offset = internal_local(program, base->name.symbol);
        if (offset < 0 || !eval_index(program, place->index.index, !index_range_covers(program->index_range, place))) {
            return false;
        }
        if (!index_range_covers(program->index_range, place)) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)base->shape->count);
            internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        }
        scale_index(program, width);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)offset);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (base->shape->count > 0) {
        if (!internal_linux32_place(program, base)) {
            return false;
        }
        internal_linux32_save(program, false);
        if (!eval_index(program, place->index.index, !index_range_covers(program->index_range, place))) {
            program->spills--;
            return false;
        }
        if (!index_range_covers(program->index_range, place)) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)base->shape->count);
            internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        program->spills--;
        scale_index(program, width);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        return true;
    }
    if (base->kind == EXPRESSION_NAME && base->name.symbol->length_label != NULL) {
        if (!eval_index(program, place->index.index, !index_range_covers(program->index_range, place))) {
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
        if (!eval_index(program, place->index.index, true)) {
            program->spills--;
            return false;
        }
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        program->spills--;
    }
    scale_index(program, width);
    internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    return true;
}

bool internal_linux32_indirect(InternalProgram *program, const Expression *place, const Expression *value, Operator op) {
    if (program->spills >= 30 || !internal_linux32_element(place->shape)) {
        return false;
    }
    int width = internal_linux32_width(place->type);
    if (width == 8) {
        bool shift = op == OP_SHIFT_LEFT || op == OP_SHIFT_RIGHT;
        if (value != NULL) {
            if (!internal_linux32_value(program, value, shift ? TYPE_INT : place->type)) {
                return false;
            }
            internal_linux32_save(program, true);
        }
        if (!internal_linux32_place(program, place)) {
            return false;
        }
        if (value == NULL) {
            internal_linux32_wide_load(program);
            return true;
        }
        if (op == OP_ASSIGN) {
            internal_linux32_wide_store(program);
            return true;
        }
        internal_linux32_save(program, false);
        internal_linux32_wide_load(program);
        if (place->type == TYPE_DOUBLE) {
            internal_linux32_push_wide(program);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
            if (!internal_linux32_float_apply(program, op, TYPE_DOUBLE)) {
                return false;
            }
        } else {
            internal_linux32_save(program, true);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
            if (!internal_linux32_wide_binary(program, op, place->type)) {
                return false;
            }
        }
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 12);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        program->spills--;
        internal_linux32_wide_store(program);
        return true;
    }
    if (place->type == TYPE_FLOAT && value != NULL && op != OP_ASSIGN) {
        if (!internal_linux32_value(program, value, TYPE_DOUBLE)) {
            return false;
        }
        internal_linux32_save(program, true);
        if (!internal_linux32_place(program, place)) {
            program->spills--;
            return false;
        }
        internal_linux32_save(program, false);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        if (!internal_linux32_float_call1(program, "sf_f32_to_f64", false)) {
            return false;
        }
        internal_linux32_push_wide(program);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
        if (!internal_linux32_float_apply(program, op, TYPE_FLOAT)) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
        program->spills -= 2;
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
        return true;
    }
    int sign = is_integer(place->type) && type_info(place->type)->is_signed ? 1 : 0;
    if (value != NULL) {
        if (!internal_linux32_value(program, value, place->type)) {
            return false;
        }
        internal_linux32_save(program, false);
    }
    if (!internal_linux32_place(program, place)) {
        return false;
    }
    if (value == NULL) {
        internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
        return true;
    }
    if (op == OP_ASSIGN) {
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    } else {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_LOAD, sign, (uint32_t)width);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        if (!internal_arithmetic(program, op, place->type)) {
            return false;
        }
        internal_linux32_narrow(program, place->type);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    }
    program->spills--;
    internal_instruction(program, ENCODER_LINUX_STORE, 0, (uint32_t)width);
    return true;
}
#endif
