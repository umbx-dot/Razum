#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_return_value(InternalProgram *program, const Statement *statement) {
    const Expression *value = statement->return_value;
    if (value == NULL) {
        return internal_riscv64_drops(program, statement->owner_drops);
    }
    ValueType type = program->function->return_type;
    bool array = type == TYPE_ARRAY;
    if (!(array ? internal_riscv64_array(program, value) : internal_riscv64_value(program, value, type))) {
        return false;
    }
    if (statement->owner_drops == NULL) {
        return true;
    }
    int reg = is_floating(type) ? ENCODER_RISCV64_FLOAT0 : ENCODER_RAX;
    internal_instruction(program, ENCODER_PUSH, reg, 0);
    program->spills++;
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RISCV64_LENGTH, 0);
        program->spills++;
    }
    bool released = internal_riscv64_drops(program, statement->owner_drops);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_LENGTH, 0);
        program->spills--;
    }
    internal_instruction(program, ENCODER_POP, reg, 0);
    program->spills--;
    return released;
}
#endif
