#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_wide_load(InternalProgram *program) {
    int lo_off = internal_linux32_lo(program->cpu);
    int hi_off = internal_linux32_hi(program->cpu);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    if (lo_off != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)lo_off);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 0);
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RAX, ENCODER_RCX);
    if (hi_off != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)hi_off);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
}

void internal_linux32_wide_store(InternalProgram *program) {
    int lo_off = internal_linux32_lo(program->cpu);
    int hi_off = internal_linux32_hi(program->cpu);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    if (lo_off != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)lo_off);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    if (hi_off != 0) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)hi_off);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    program->spills--;
}

bool internal_linux32_wide_binary(InternalProgram *program, Operator op, ValueType type) {
    if (op == OP_BIT_AND || op == OP_BIT_OR || op == OP_BIT_XOR) {
        Linux32Binary bin = op == OP_BIT_AND ? LINUX32_AND : (op == OP_BIT_OR ? LINUX32_OR : LINUX32_XOR);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LINUX_BINARY, bin, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_LINUX_BINARY, bin, 0);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        program->spills--;
        return true;
    }
    int *target = NULL;
    bool is_signed = type == TYPE_LONG;
    switch (op) {
        case OP_ADD: target = &program->linux32_add64_label; break;
        case OP_SUBTRACT: target = &program->linux32_sub64_label; break;
        case OP_MULTIPLY: target = &program->linux32_mul64_label; break;
        case OP_SHIFT_LEFT: target = &program->linux32_shl64_label; break;
        case OP_SHIFT_RIGHT: target = is_signed ? &program->linux32_sar64_label : &program->linux32_shr64_label; break;
        case OP_DIVIDE:
        case OP_REMAINDER:
            if (!program->divide_fault_label) {
                program->divide_fault_label = internal_label(program);
            }
            if (!program->linux32_udiv64_label) {
                program->linux32_udiv64_label = internal_label(program);
            }
            if (is_signed && !program->linux32_sdiv64_label) {
                program->linux32_sdiv64_label = internal_label(program);
            }
            internal_call(program, is_signed ? program->linux32_sdiv64_label : program->linux32_udiv64_label);
            if (op == OP_REMAINDER) {
                internal_linux32_restore(program, true);
            } else {
                internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
                program->spills--;
            }
            return true;
        default:
            return false;
    }
    if (!*target) {
        *target = internal_label(program);
    }
    internal_call(program, *target);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    program->spills--;
    return true;
}

bool internal_linux32_wide_compare(InternalProgram *program, const Expression *value, int label) {
    Operator op = value->binary.operator;
    int condition = internal_condition(op);
    ValueType type = value->binary.operation;
    if (condition < 0 || !internal_linux32_wide(type) || program->spills > 30) {
        return false;
    }
    if (!internal_linux32_value(program, value->binary.left, type)) {
        return false;
    }
    internal_linux32_save(program, true);
    if (!internal_linux32_value(program, value->binary.right, type)) {
        return false;
    }
    internal_linux32_save(program, true);
    int pass = internal_label(program);
    int fail = internal_label(program);
    int done = internal_label(program);
    bool is_signed = type == TYPE_LONG;
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 12);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, is_signed ? 0U : 1U);
    if (op == OP_EQUAL) {
        internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_NOT_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_NOT_EQUAL);
    } else if (op == OP_NOT_EQUAL) {
        internal_instruction(program, ENCODER_JUMP_IF, pass, ENCODER_NOT_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_JUMP_IF, fail, ENCODER_EQUAL);
    } else {
        int hi_less = is_signed ? ENCODER_LESS : ENCODER_BELOW;
        int hi_greater = is_signed ? ENCODER_GREATER : ENCODER_ABOVE;
        bool want_less = op == OP_LESS || op == OP_LESS_EQUAL;
        internal_instruction(program, ENCODER_JUMP_IF, want_less ? pass : fail, (uint32_t)hi_less);
        internal_instruction(program, ENCODER_JUMP_IF, want_less ? fail : pass, (uint32_t)hi_greater);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
        int lo_cond = op == OP_LESS ? ENCODER_BELOW :
                      op == OP_LESS_EQUAL ? ENCODER_BELOW_EQUAL :
                      op == OP_GREATER ? ENCODER_ABOVE : ENCODER_ABOVE_EQUAL;
        internal_instruction(program, ENCODER_JUMP_IF, fail, (uint32_t)lo_cond ^ 1);
    }
    internal_instruction(program, ENCODER_LABEL, pass, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_JUMP, done, 0);
    internal_instruction(program, ENCODER_LABEL, fail, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    internal_instruction(program, ENCODER_JUMP, label, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    program->spills -= 2;
    return true;
}
#endif
