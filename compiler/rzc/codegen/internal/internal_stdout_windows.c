#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_stdout_windows(InternalProgram *program) {
    static const int saved[] = {ENCODER_RBX, ENCODER_RSI, ENCODER_RDI, ENCODER_R12, ENCODER_R13};
    int saved_count = (int)(sizeof saved / sizeof saved[0]);
    int file_slot = rzc_pe_import_slot(ENCODER_PE_WRITE_FILE);
    int console_slot = rzc_pe_import_slot(ENCODER_PE_WRITE_CONSOLE);
    enum { FRAME = 48, OVERLAPPED = 32, WRITTEN = 40 };

    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_LABEL, 0);
    for (int index = 0; index < saved_count; index++) {
        internal_instruction(program, ENCODER_PUSH, saved[index], 0);
    }
    internal_instruction(program, ENCODER_SUB_RSP, 0, FRAME);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RCX);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RDI, ENCODER_RDX);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_R12, ENCODER_R8);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_R13, ENCODER_R9);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)-11);
    internal_instruction(program, ENCODER_CALL_RIP, rzc_pe_import_slot(ENCODER_PE_GET_STD_HANDLE), 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RBX, ENCODER_RAX);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RBX);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RDX, WRITTEN);
    internal_instruction(program, ENCODER_CALL_RIP, rzc_pe_import_slot(ENCODER_PE_GET_CONSOLE_MODE), 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_FILE, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_R12);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RDI, ENCODER_R13);
    internal_instruction(program, ENCODER_LOAD_RIP, ENCODER_R12, (uint32_t)console_slot);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_R13, 2);
    internal_instruction(program, ENCODER_JUMP, ENCODER_WRITE_AGAIN, 0);
    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_FILE, 0);
    internal_instruction(program, ENCODER_LOAD_RIP, ENCODER_R12, (uint32_t)file_slot);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_R13, 1);

    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_AGAIN, 0);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RCX, ENCODER_RBX);
    internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RSI);
    internal_instruction(program, ENCODER_MOV_REG32, ENCODER_R8, ENCODER_RDI);
    internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_R9, WRITTEN);
    internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RAX, OVERLAPPED);
    internal_instruction(program, ENCODER_CALL_REG, ENCODER_R12, 0);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, WRITTEN);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RDI);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_ABOVE);
    internal_instruction(program, ENCODER_SUB_REG64, ENCODER_RDI, ENCODER_RAX);
    internal_instruction(program, ENCODER_JUMP_IF, ENCODER_WRITE_DONE, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_MUL_REG64, ENCODER_RAX, ENCODER_R13);
    internal_instruction(program, ENCODER_ADD_REG64, ENCODER_RSI, ENCODER_RAX);
    internal_instruction(program, ENCODER_JUMP, ENCODER_WRITE_AGAIN, 0);

    internal_instruction(program, ENCODER_LABEL, ENCODER_WRITE_DONE, 0);
    internal_instruction(program, ENCODER_ADD_RSP, 0, FRAME);
    for (int index = saved_count; index > 0; index--) {
        internal_instruction(program, ENCODER_POP, saved[index - 1], 0);
    }
    internal_instruction(program, ENCODER_RET, 0, 0);
}
#endif
