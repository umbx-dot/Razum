#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_bounds(InternalProgram *program, int condition) {
    if (program->bounds_fault_label == 0) {
        program->bounds_fault_label = internal_label(program);
    }
    internal_instruction_extra(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_JUMP_IF, program->bounds_fault_label, (uint32_t)condition);
}

void internal_linux32_runtime(InternalProgram *program) {
    if (program->allocate_array_label) {
        internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_SYSCALL, 192, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4096);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, UINT32_MAX - 8190);
        internal_linux32_bounds(program, ENCODER_BELOW_EQUAL);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 4096);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_POP, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
    if (program->release_array_label) {
        int done = internal_label(program);
        internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 8);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 4);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_SYSCALL, 91, 0);
        internal_instruction(program, ENCODER_LABEL, done, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
    if (program->bounds_fault_label) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 101);
        internal_instruction(program, ENCODER_LINUX_EXIT, 0, 0);
    }
    internal_linux32_divmod(program);
    internal_linux32_io(program);
    internal_linux32_wide_runtime(program);
}
#endif
