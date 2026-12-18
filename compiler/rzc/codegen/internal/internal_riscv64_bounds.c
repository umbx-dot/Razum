#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
void internal_riscv64_bounds(InternalProgram *program, int index, int limit, uint32_t condition) {
    if (program->bounds_fault_label == 0) {
        program->bounds_fault_label = internal_label(program);
    }
    internal_instruction(program, ENCODER_CMP_REG64, index, (uint32_t)limit);
    internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, condition);
}
#endif
