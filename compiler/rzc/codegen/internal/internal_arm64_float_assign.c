#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_float_assign(InternalProgram *program, const Expression *target, const Expression *value, Operator op) {
    ValueType type = target->type;
    unsigned size = (unsigned)type_info(type)->size;
    int offset = target->kind == EXPRESSION_NAME ? internal_local(program, target->name.symbol) : -1;
    if ((offset < 0 && program->spills == 32) || !internal_arm64_value(program, value, op == OP_ASSIGN ? type : TYPE_DOUBLE)) {
        return false;
    }
    if (offset < 0) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_ARM64_FLOAT0, 0);
        program->spills++;
        bool addressed = internal_arm64_place(program, target);
        program->spills--;
        if (!addressed) {
            return false;
        }
        internal_instruction(program, ENCODER_POP, ENCODER_ARM64_FLOAT0, 0);
    }
    if (op != OP_ASSIGN) {
        internal_arm64_float_unary(program, ARM64_FLOAT_MOVE, ENCODER_ARM64_FLOAT1, ENCODER_ARM64_FLOAT0);
        if (offset >= 0) {
            internal_arm64_stack(program, true, ENCODER_ARM64_FLOAT0, offset, size, false);
        } else {
            internal_instruction_extra(program, ENCODER_ARM64_LOAD_MEMORY, ENCODER_ARM64_FLOAT0, ENCODER_RAX, size);
        }
        if (type == TYPE_FLOAT) {
            internal_arm64_float_unary(program, ARM64_FLOAT_WIDEN, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
        }
        if (!internal_arm64_float_arithmetic(program, op)) {
            return false;
        }
        if (type == TYPE_FLOAT) {
            internal_arm64_float_unary(program, ARM64_FLOAT_NARROW, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
        }
    }
    if (offset >= 0) {
        internal_arm64_stack(program, false, ENCODER_ARM64_FLOAT0, offset, size, false);
    } else {
        internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_ARM64_FLOAT0, ENCODER_RAX, size);
    }
    return true;
}
#endif
