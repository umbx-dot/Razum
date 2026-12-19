#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
bool internal_riscv64_allocate(InternalProgram *program, const Expression *value) {
    const Expression *count = value->allocation.count;
    ValueType type = value->allocation.element->kind;
    Shape array = {.kind = TYPE_ARRAY, .element = value->allocation.element};
    int width = internal_riscv64_array_width(&array);
    if ((!is_integer(type) && !is_floating(type) && type != TYPE_BOOL) || width == 0 || count == NULL ||
        !value->allocation.checked || program->spills == 32 ||
        !internal_riscv64_value(program, count, TYPE_LONG)) {
        return false;
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, INT32_MAX);
    internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RCX, ENCODER_ABOVE);
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_riscv64_scale(program, ENCODER_RAX, width);
    if (program->allocate_array_label == 0) {
        program->allocate_array_label = internal_label(program);
    }
    internal_call(program, program->allocate_array_label);
    internal_instruction(program, ENCODER_POP, ENCODER_RISCV64_LENGTH, 0);
    internal_riscv64_bounds(program, ENCODER_RAX, ENCODER_RISCV64_ZERO, ENCODER_EQUAL);
    return true;
}
#endif
