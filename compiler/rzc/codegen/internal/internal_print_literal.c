#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>

bool internal_print_literal(InternalProgram *program, const char *bytes, size_t length) {
    if (program->windows && length > ENCODER_WINDOWS_LITERAL_LIMIT - 2) {
        return false;
    }
    size_t newline = program->windows ? 2 : 1;
    if (program->data.length >= INT_MAX - newline || length > INT_MAX - newline - program->data.length) {
        return false;
    }
    uint32_t offset = (uint32_t)program->data.length;
    text_append_bytes(&program->data, bytes, length);
    text_append_bytes(&program->data, program->windows ? "\r\n" : "\n", newline);
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        if (program->windows) {
            internal_instruction_extra(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, offset, 0);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)(length + newline));
            internal_instruction(program, ENCODER_SYSCALL, 4, 0);
            return true;
        }
        internal_instruction(program, ENCODER_LINUX_WRITE_LITERAL, (int)offset, (uint32_t)(length + newline));
        program->extra_code_padding += 32;
        return true;
    }
#endif
    if (program->windows && program->cpu == TARGET_CPU_X64) {
        if (program->data.length >= INT_MAX - 2 * ENCODER_WINDOWS_LITERAL_LIMIT - 1) {
            return false;
        }
        if ((program->data.length & 1) != 0) {
            text_append_bytes(&program->data, "", 1);
        }
        size_t wide = program->data.length;
        if (!internal_utf16(&program->data, bytes, length)) {
            return false;
        }
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RCX, offset);
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_R8, (uint32_t)wide);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_R9, (uint32_t)((program->data.length - wide) / 2));
    } else {
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RSI, offset);
    }
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, (uint32_t)(length + newline));
    internal_call(program, ENCODER_WRITE_LABEL);
    program->writes = true;
    return true;
}
#endif
