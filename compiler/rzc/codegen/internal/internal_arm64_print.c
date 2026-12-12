#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_print(InternalProgram *program, const Function *target, const Expression *value) {
    const char *path = target->source_path;
    ValueType type;
    if (strcmp(path, "<rzc>/libraries/stdio/output/print_long.rz") == 0) {
        type = TYPE_LONG;
    } else if (strcmp(path, "<rzc>/libraries/stdio/output/print_ulong.rz") == 0) {
        type = TYPE_ULONG;
    } else if (strcmp(path, "<rzc>/libraries/stdio/output/print_char.rz") == 0) {
        type = TYPE_CHAR;
    } else if (strcmp(path, "<rzc>/libraries/stdio/output/print_bool.rz") == 0) {
        type = TYPE_BOOL;
    } else {
        return false;
    }
    if (!internal_arm64_value(program, value, type)) {
        return false;
    }
    if (type == TYPE_BOOL) {
        int otherwise = internal_label(program);
        int done = internal_label(program);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, otherwise, ENCODER_EQUAL);
        if (!internal_print_literal(program, "true", 4)) {
            return false;
        }
        internal_instruction(program, ENCODER_JUMP, done, 0);
        internal_instruction(program, ENCODER_LABEL, otherwise, 0);
        if (!internal_print_literal(program, "false", 5)) {
            return false;
        }
        internal_instruction(program, ENCODER_LABEL, done, 0);
    } else if (type == TYPE_CHAR) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 10 << 8);
        internal_instruction(program, ENCODER_ARM64_INTEGER_BINARY, ARM64_OR, ARM64_WIDE);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RSI, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, 2);
        internal_call(program, ENCODER_WRITE_LABEL);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    } else {
        if (program->decimal_label == 0) {
            program->decimal_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RSI, type == TYPE_LONG ? 1 : 0);
        internal_call(program, program->decimal_label);
    }
    program->writes = true;
    return true;
}
#endif
