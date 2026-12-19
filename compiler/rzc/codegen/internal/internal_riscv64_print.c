#include "codegen/internal/internal.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <limits.h>
#include <string.h>

#include "checking/checking.h"

static bool write_boolean(InternalProgram *program, bool newline) {
    size_t true_length = newline ? 5 : 4;
    size_t false_length = newline ? 6 : 5;
    if (program->data.length > INT_MAX - true_length - false_length) {
        return false;
    }
    uint32_t first = (uint32_t)program->data.length;
    text_append_bytes(&program->data, "true\n", true_length);
    text_append_bytes(&program->data, "false\n", false_length);
    int otherwise = internal_label(program);
    int write = internal_label(program);
    internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
    internal_instruction(program, ENCODER_JUMP_IF, otherwise, ENCODER_EQUAL);
    internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RSI, first);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, (uint32_t)true_length);
    internal_instruction(program, ENCODER_JUMP, write, 0);
    internal_instruction(program, ENCODER_LABEL, otherwise, 0);
    internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RSI, first + (uint32_t)true_length);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, (uint32_t)false_length);
    internal_instruction(program, ENCODER_LABEL, write, 0);
    internal_call(program, ENCODER_WRITE_LABEL);
    return true;
}

bool internal_riscv64_print(InternalProgram *program, const Function *target, const Expression *value) {
    static const char root[] = "<rzc>/libraries/stdio/output/";
    if (strncmp(target->source_path, root, sizeof root - 1) != 0) {
        return false;
    }
    const char *name = target->source_path + sizeof root - 1;
    if (value == NULL) {
        if (strcmp(name, "linux/print_line.rz") == 0) {
            internal_riscv64_output_lock(program, true, false);
            bool printed = internal_print_literal(program, "", 0);
            internal_riscv64_output_lock(program, false, false);
            return printed;
        }
        return strcmp(name, "flush_output.rz") == 0;
    }
    bool newline = strncmp(name, "print_", 6) == 0;
    if (!newline && strncmp(name, "write_", 6) != 0) {
        return false;
    }
    name += 6;
    ValueType type;
    if (strcmp(name, "long.rz") == 0) {
        type = TYPE_LONG;
    } else if (strcmp(name, "ulong.rz") == 0) {
        type = TYPE_ULONG;
    } else if (strcmp(name, "bool.rz") == 0) {
        type = TYPE_BOOL;
    } else if (strcmp(name, "char.rz") == 0) {
        type = TYPE_CHAR;
    } else if (strcmp(name, "string.rz") == 0) {
        type = TYPE_STRING;
    } else if (strcmp(name, "chars.rz") == 0) {
        type = TYPE_ARRAY;
    } else if (strcmp(name, "float.rz") == 0 || strcmp(name, "double.rz") == 0) {
        type = name[0] == 'f' ? TYPE_FLOAT : TYPE_DOUBLE;
    } else if (strcmp(name, "formatted_text.rz") == 0 && !newline) {
        const Function *writer = program->runtime_libraries == NULL ? NULL :
                                 find_function(program->runtime_libraries, "arm64_write_formatted_text");
        if (writer == NULL || !internal_riscv64_value(program, value, TYPE_STRING)) {
            return false;
        }
        internal_riscv64_output_lock(program, true, true);
        internal_call(program, internal_function_label(program, writer));
        internal_riscv64_output_lock(program, false, false);
        program->writes = true;
        return true;
    } else {
        return false;
    }
    if (!(type == TYPE_ARRAY ? internal_riscv64_array(program, value) : internal_riscv64_value(program, value, type))) {
        return false;
    }
    if (is_floating(type)) {
        const Function *writer = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, "arm64_write_real");
        if (writer == NULL) {
            return false;
        }
        int fp = ENCODER_RISCV64_FLOAT0;
        if (type == TYPE_FLOAT) {
            internal_riscv64_float_op(program, RISCV64_FP_WIDEN, fp, fp, ENCODER_RISCV64_ZERO);
        }
        internal_riscv64_float_op(program, RISCV64_FP_DOUBLE_TO_BITS, ENCODER_RAX, fp, ENCODER_RISCV64_ZERO);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RSI, type == TYPE_FLOAT ? 7 : 15);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline);
        internal_call(program, internal_function_label(program, writer));
    } else if (type == TYPE_BOOL) {
        internal_riscv64_output_lock(program, true, true);
        bool printed = write_boolean(program, newline);
        internal_riscv64_output_lock(program, false, false);
        if (!printed) {
            return false;
        }
    } else if (type == TYPE_CHAR) {
        internal_riscv64_output_lock(program, true, true);
        if (newline) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 10 << 8);
            internal_arithmetic(program, OP_BIT_OR, TYPE_INT);
        }
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RSI, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline ? 2 : 1);
        internal_call(program, ENCODER_WRITE_LABEL);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
        internal_riscv64_output_lock(program, false, false);
    } else if (type == TYPE_STRING || type == TYPE_ARRAY) {
        if (type == TYPE_STRING) {
            if (program->riscv64_text_length_label == 0) {
                program->riscv64_text_length_label = internal_label(program);
            }
            internal_call(program, program->riscv64_text_length_label);
            internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RAX);
        } else {
            internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RDX, ENCODER_RISCV64_LENGTH);
            internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RAX);
        }
        bool sync = type != TYPE_ARRAY ||
                    strcmp(program->function->source_path, "<rzc>/libraries/stdio/internal/arm64/write_formatted_text.rz") != 0;
        if (sync) {
            internal_riscv64_output_lock(program, true, true);
        }
        internal_call(program, ENCODER_WRITE_LABEL);
        bool printed = !newline || internal_print_literal(program, "", 0);
        if (sync) {
            internal_riscv64_output_lock(program, false, false);
        }
        program->writes = true;
        return printed;
    } else {
        internal_riscv64_output_lock(program, true, true);
        if (program->decimal_label == 0) {
            program->decimal_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RSI, type == TYPE_LONG);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RDX, newline);
        internal_call(program, program->decimal_label);
        internal_riscv64_output_lock(program, false, false);
    }
    program->writes = true;
    return true;
}
#endif
