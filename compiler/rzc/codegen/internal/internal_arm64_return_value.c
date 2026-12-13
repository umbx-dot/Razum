#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_return_value(InternalProgram *program, const Statement *statement) {
    const Expression *value = statement->return_value;
    const OwnerDrop *drops = statement->owner_drops;
    if (value == NULL) {
        return internal_arm64_drops(program, drops);
    }
    ValueType type = program->function->return_type;
    bool array = type == TYPE_ARRAY;
    if (!(array ? internal_arm64_array(program, value) : internal_arm64_value(program, value, type))) {
        return false;
    }
    if (drops == NULL) {
        return true;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    program->spills++;
    if (array) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
        program->spills++;
    }
    bool released = internal_arm64_drops(program, drops);
    if (array) {
        internal_instruction(program, ENCODER_POP, ENCODER_RDX, 0);
        program->spills--;
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    program->spills--;
    return released;
}
#endif
