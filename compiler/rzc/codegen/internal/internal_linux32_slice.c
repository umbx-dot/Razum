#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_slice(InternalProgram *program, const Expression *value) {
    bool shrink = value->call.shrinks_array;
    const Expression *base = LIST_AT(value->call.arguments, Expression, 0);
    const Expression *count = LIST_AT(value->call.arguments, Expression, shrink ? 1 : 2);
    if (program->spills > 30 || count->type != TYPE_INT) {
        return false;
    }
    if (!shrink) {
        const Expression *start = LIST_AT(value->call.arguments, Expression, 1);
        if (start->type != TYPE_INT || !internal_expression(program, start)) {
            return false;
        }
        internal_linux32_save(program, false);
    }
    if (!internal_expression(program, count)) {
        return false;
    }
    internal_linux32_save(program, false);
    if (!internal_linux32_array(program, base)) {
        return false;
    }
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
    if (!shrink) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        internal_linux32_bounds(program, ENCODER_BELOW);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
    }
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
    internal_linux32_bounds(program, ENCODER_BELOW);
    if (shrink) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
    } else {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 8);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_MUL_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
    if (!shrink) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    }
    program->spills -= shrink ? 1 : 2;
    return true;
}
#endif
