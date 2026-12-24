#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_console_entry(InternalProgram *program, int main_label, int argument_label, int flush_label) {
    if (program->windows) {
        internal_instruction(program, ENCODER_SUB_RSP, 0, 40);
    }
    if (argument_label >= 0) {
        internal_instruction(program, ENCODER_CALL, argument_label, 0);
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RAX);
#ifdef RAZUM_ARM64_ENCODER
    } else if (program->cpu == TARGET_CPU_ARM64) {
        internal_instruction(program, ENCODER_ARM64_SAVE_ENTRY_STACK, 0, 0);
        if (program->arguments) {
            internal_arm64_stack(program, true, ENCODER_ARM64_FIRST_ARGUMENT + 1, 0, 8, false);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_ARM64_FIRST_ARGUMENT, 8);
        }
#endif
#ifdef RAZUM_RISCV64_ENCODER
    } else if (program->cpu == TARGET_CPU_RISCV64) {
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RISCV64_ENTRY, ENCODER_RSP);
        if (program->arguments) {
            internal_instruction(program, ENCODER_RISCV64_LOAD_STACK64, ENCODER_RISCV64_LENGTH, 0);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 8);
        }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    } else if (linux32_cpu(program->cpu) && program->linux32_entry_sp) {
        uint32_t base = program->cpu == TARGET_CPU_SPARC ? 64U : 0U;
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, base);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, 0, 2U);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 4);
        if (program->arguments) {
            internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, base);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, base + 4);
            internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
            internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
        }
#endif
    }
    internal_instruction(program, ENCODER_CALL, main_label, 0);
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu) && program->arguments) {
        internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
    }
#endif
    if (flush_label >= 0) {
        uint32_t slot = program->windows ? 32 : 16;
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, slot);
        internal_instruction(program, ENCODER_CALL, flush_label, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, slot);
    }
    if (program->windows) {
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        bool foreign = program->import_symbols.length != 0;
        internal_instruction(program, foreign ? ENCODER_CALL_IMPORT : ENCODER_CALL_RIP,
                             foreign ? ENCODER_PE_EXIT_PROCESS : rzc_pe_import_slot(ENCODER_PE_EXIT_PROCESS), 0);
    } else if (program->cpu != TARGET_CPU_X64) {
        internal_instruction(program, ENCODER_LINUX_EXIT, 0, 0);
    } else {
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RDI, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 231);
        internal_instruction(program, ENCODER_SYSCALL, 0, 0);
    }
}
#endif
