#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear) {
    for (int index = structure->fields.count - 1; index >= 0; index--) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        int field_offset = internal_linux32_field_offset(structure, field);
        int at = offset + field_offset;
        if (owned_record(field->shape)) {
            internal_linux32_record_owners(program, field->shape->structure, at, clear);
        } else if (pointer_mode(field->shape) == POINTER_OWNED) {
            if (clear) {
                internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
                internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)at);
                if (managed_array(field->shape)) {
                    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)at + 4);
                }
            } else {
                internal_linux32_release(program, at);
            }
        }
    }
}

bool internal_linux32_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset) {
    int size = internal_linux32_storage(value->shape);
    if (size <= 0 || size > ENCODER_LINUX32_FRAME_MAX - 15) {
        return false;
    }
    int scratch = (size + 15) & ~15;
    if (scratch > ENCODER_LINUX32_FRAME_MAX - program->frame - program->linux32_temporary) {
        return false;
    }
    internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)scratch);
    program->linux32_temporary += scratch;
    bool called = internal_linux32_call_into(program, value, 0, false);
    program->linux32_temporary -= scratch;
    if (!called) {
        return false;
    }
    if (target == NULL) {
        internal_linux32_record_owners(program, value->shape->structure, 0, false);
    } else {
        int destination = offset + scratch;
        internal_linux32_record_owners(program, target->shape->structure, destination, false);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)destination);
        internal_linux32_copy(program, size, (destination & 3) == 0 && internal_linux32_alignment(target->shape) >= 4);
    }
    internal_instruction(program, ENCODER_ADD_RSP, 0, (uint32_t)scratch);
    return true;
}

bool internal_linux32_assign(InternalProgram *program, const Expression *target, const Expression *value,
                             Operator op, bool replaces) {
    if (is_aggregate(target->type)) {
        int size = internal_linux32_storage(target->shape);
        bool moves = owned_record(target->shape);
        if (size < 0 || op != OP_ASSIGN || managed_array(target->shape) || program->spills >= 32 ||
            (moves && target->kind != EXPRESSION_NAME)) {
            return false;
        }
        if (moves) {
            if (value->kind == EXPRESSION_NAME && value->name.symbol == target->name.symbol) {
                return true;
            }
            int offset = internal_local(program, target->name.symbol);
            if (offset < 0) {
                return false;
            }
            if (replaces) {
                if (value->kind == EXPRESSION_CALL) {
                    return internal_linux32_record_call(program, value, target->name.symbol, offset);
                }
                internal_linux32_record_owners(program, target->shape->structure, offset, false);
            }
            return internal_linux32_initialize(program, target->shape, offset, value);
        }
        if (!internal_linux32_place(program, value)) {
            return false;
        }
        internal_linux32_save(program, false);
        bool addressed = internal_linux32_place(program, target);
        if (!addressed) {
            program->spills--;
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        program->spills--;
        internal_linux32_copy(program, size, internal_linux32_alignment(target->shape) >= 4);
        return true;
    }
    if (target->kind == EXPRESSION_INDEX) {
        return internal_linux32_index(program, target, value, op);
    }
    return internal_linux32_indirect(program, target, value, op);
}
#endif
