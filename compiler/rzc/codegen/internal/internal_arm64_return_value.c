#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_return_value(InternalProgram *program, const Statement *statement) {
    const Expression *value = statement->return_value;
    const OwnerDrop *drops = statement->owner_drops;
    if (value == NULL) {
        return internal_arm64_drops(program, drops);
    }
    if (owned_record(program->function->return_shape)) {
        int destination = program->frame - 8;
        if (value->kind == EXPRESSION_CALL) {
            return internal_arm64_call_into(program, value, destination, true) && internal_arm64_drops(program, drops);
        }
        int source = value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
        if (source < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RCX, (uint32_t)source);
        internal_arm64_stack(program, true, ENCODER_RAX, destination, 8, false);
        internal_arm64_copy(program, shape_size(value->shape));
        internal_arm64_record_owners(program, value->shape->structure, source, true);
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
    int reg = is_floating(type) ? ENCODER_ARM64_FLOAT0 : ENCODER_RAX;
    internal_instruction(program, ENCODER_PUSH, reg, 0);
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
    internal_instruction(program, ENCODER_POP, reg, 0);
    program->spills--;
    return released;
}
#endif
