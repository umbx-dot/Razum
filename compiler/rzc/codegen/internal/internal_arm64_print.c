#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "checking/checking.h"

bool internal_arm64_print(InternalProgram *program, const Function *target, const Expression *value) {
    static const char ROOT[] = "<rzc>/libraries/stdio/output/";
    if (strncmp(target->source_path, ROOT, sizeof ROOT - 1) != 0) {
        return false;
    }
    const char *name = target->source_path + sizeof ROOT - 1;
    if (value == NULL) {
        if (strcmp(name, "linux/print_line.rz") == 0) {
            internal_arm64_output_lock(program, true, false);
            bool printed = internal_print_literal(program, "", 0);
            internal_arm64_output_lock(program, false, false);
            return printed;
        }
        return strcmp(name, "flush_output.rz") == 0;
    }
    bool newline = strncmp(name, "print_", 6) == 0;
    if (!newline && strncmp(name, "write_", 6) != 0) {
        return false;
    }
    name += 6;
    if (strcmp(name, "string.rz") == 0) {
        if (!internal_arm64_value(program, value, TYPE_STRING)) {
            return false;
        }
        internal_instruction(program, ENCODER_ARM64_TEXT_LENGTH, 0, 0);
        internal_arm64_output_lock(program, true, true);
        internal_arm64_write(program);
        bool printed = !newline || internal_print_literal(program, "", 0);
        internal_arm64_output_lock(program, false, false);
        return printed;
    }
    if (strcmp(name, "chars.rz") == 0) {
        if (!internal_arm64_array(program, value)) {
            return false;
        }
        bool sync = strcmp(program->function->source_path, "<rzc>/libraries/stdio/internal/arm64/write_formatted_text.rz") != 0;
        if (sync) {
            internal_arm64_output_lock(program, true, true);
        }
        internal_arm64_write(program);
        bool printed = !newline || internal_print_literal(program, "", 0);
        if (sync) {
            internal_arm64_output_lock(program, false, false);
        }
        return printed;
    }
    if (strcmp(name, "double.rz") == 0 || strcmp(name, "float.rz") == 0) {
        bool single = name[0] == 'f';
        const Function *writer = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, "arm64_write_real");
        if (writer == NULL || !internal_arm64_value(program, value, single ? TYPE_FLOAT : TYPE_DOUBLE)) {
            return false;
        }
        if (single) {
            internal_arm64_float_unary(program, ARM64_FLOAT_WIDEN, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
        }
        internal_arm64_float_unary(program, ARM64_FLOAT_TO_BITS, ENCODER_RAX, ENCODER_ARM64_FLOAT0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_ARM64_FIRST_ARGUMENT + 1, single ? 7 : 15);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline ? 1 : 0);
        internal_call(program, internal_function_label(program, writer));
        program->writes = true;
        return true;
    }
    if (strcmp(name, "formatted_text.rz") == 0 && !newline) {
        const Function *writer = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, "arm64_write_formatted_text");
        if (writer == NULL || !internal_arm64_value(program, value, TYPE_STRING)) {
            return false;
        }
        internal_arm64_output_lock(program, true, true);
        internal_call(program, internal_function_label(program, writer));
        internal_arm64_output_lock(program, false, false);
        program->writes = true;
        return true;
    }
    ValueType type;
    if (strcmp(name, "long.rz") == 0) {
        type = TYPE_LONG;
    } else if (strcmp(name, "ulong.rz") == 0) {
        type = TYPE_ULONG;
    } else if (strcmp(name, "char.rz") == 0) {
        type = TYPE_CHAR;
    } else if (strcmp(name, "bool.rz") == 0) {
        type = TYPE_BOOL;
    } else {
        return false;
    }
    if (!internal_arm64_value(program, value, type)) {
        return false;
    }
    internal_arm64_output_lock(program, true, true);
    if (type == TYPE_BOOL) {
        uint32_t yes_length = newline ? 5 : 4;
        uint32_t no_length = newline ? 6 : 5;
        int yes = internal_string_data(program, newline ? "true\n" : "true", yes_length);
        int no = internal_string_data(program, newline ? "false\n" : "false", no_length);
        if (yes < 0 || no < 0) {
            return false;
        }
        int otherwise = internal_label(program);
        int text = internal_label(program);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, otherwise, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)yes);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, yes_length);
        internal_instruction(program, ENCODER_JUMP, text, 0);
        internal_instruction(program, ENCODER_LABEL, otherwise, 0);
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)no);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, no_length);
        internal_instruction(program, ENCODER_LABEL, text, 0);
        internal_arm64_write(program);
    } else if (type == TYPE_CHAR) {
        if (newline) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 10 << 8);
            internal_instruction(program, ENCODER_ARM64_INTEGER_BINARY, ARM64_OR, ARM64_WIDE);
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RSI, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline ? 2 : 1);
        internal_call(program, ENCODER_WRITE_LABEL);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
    } else {
        if (program->decimal_label == 0) {
            program->decimal_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RSI, type == TYPE_LONG ? 1 : 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline ? 1 : 0);
        internal_call(program, program->decimal_label);
    }
    internal_arm64_output_lock(program, false, false);
    program->writes = true;
    return true;
}
#endif
