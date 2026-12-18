#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
enum {
    RISCV64_MMAP = 222, RISCV64_MUNMAP = 215, RISCV64_PROT_READ_WRITE = 3,
    RISCV64_MAP_PRIVATE_ANONYMOUS = 34, RISCV64_ALLOCATION_HEADER = 16
};

static void allocate_array(InternalProgram *program) {
    int failed = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->allocate_array_label, 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, RISCV64_ALLOCATION_HEADER);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RSI, ENCODER_RCX);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, RISCV64_PROT_READ_WRITE);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDI, RISCV64_MAP_PRIVATE_ANONYMOUS);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_R8, UINT32_MAX);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_R9, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RISCV64_SYSCALL_NUMBER, RISCV64_MMAP);
    internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, failed, ENCODER_LESS_EQUAL);
    internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, ENCODER_RSI, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RAX, ENCODER_RCX);
    internal_instruction(program, ENCODER_RET, 0, 0);
    internal_instruction(program, ENCODER_LABEL, failed, 0);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

static void release_array(InternalProgram *program) {
    int done = internal_label(program);
    internal_instruction(program, ENCODER_LABEL, program->release_array_label, 0);
    internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, RISCV64_ALLOCATION_HEADER);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RAX, ENCODER_RCX);
    internal_instruction_extra(program, ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RSI, ENCODER_RAX, 1);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RISCV64_SYSCALL_NUMBER, RISCV64_MUNMAP);
    internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    internal_instruction(program, ENCODER_LABEL, done, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
}

void internal_riscv64_runtime(InternalProgram *program) {
    if (program->decimal_label != 0) {
        internal_riscv64_decimal(program);
    }
    if (program->riscv64_text_length_label != 0) {
        internal_riscv64_text_length(program);
    }
    if (program->bounds_fault_label != 0) {
        internal_instruction(program, ENCODER_LABEL, program->bounds_fault_label, 0);
        internal_instruction(program, ENCODER_TRAP, 0, 0);
    }
    if (program->allocate_array_label != 0) {
        allocate_array(program);
    }
    if (program->release_array_label != 0) {
        release_array(program);
    }
}
#endif
