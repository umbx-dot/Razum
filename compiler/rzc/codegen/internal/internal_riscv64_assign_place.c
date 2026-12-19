#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_assign_place(InternalProgram *program, const Expression *target, const Expression *value, Operator op, bool replaces) {
    if (is_floating(target->type)) {
        return internal_riscv64_float_assign(program, NULL, target, value, op);
    }
    if (is_aggregate(target->type)) {
        int size = internal_riscv64_storage(target->shape);
        bool moves = owned_record(target->shape);
        if (size < 0 || op != OP_ASSIGN || managed_array(target->shape) || program->spills == 32 ||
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
                    return internal_riscv64_record_call(program, value, target->name.symbol, offset);
                }
                internal_riscv64_record_owners(program, target->shape->structure, offset, false);
            }
            return internal_riscv64_initialize_stack(program, target->shape, offset, value);
        }
        if (!internal_riscv64_place(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool addressed = internal_riscv64_place(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_riscv64_copy(program, size, shape_alignment(target->shape) >= 8);
        return true;
    }
    if (!internal_riscv64_value(program, value, target->type)) {
        return false;
    }
    int offset = target->kind == EXPRESSION_INDEX ? internal_riscv64_index_slot(program, target) : -1;
    if (offset < 0) {
        if (program->spills == 32) {
            return false;
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        program->spills++;
        bool addressed = internal_riscv64_place(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
    if (op != OP_ASSIGN) {
        if (offset >= 0) {
            internal_riscv64_stack_value(program, true, ENCODER_RCX, offset, target->type);
        } else {
            internal_riscv64_memory(program, true, ENCODER_RCX, ENCODER_RDX, target->type);
        }
        if (!internal_arithmetic(program, op, target->type)) {
            return false;
        }
    }
    if (offset >= 0) {
        internal_riscv64_stack_value(program, false, ENCODER_RAX, offset, target->type);
    } else {
        internal_riscv64_memory(program, false, ENCODER_RAX, ENCODER_RDX, target->type);
    }
    return true;
}
#endif
