#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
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
    internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, first);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)true_length);
    internal_instruction(program, ENCODER_JUMP, write, 0);
    internal_instruction(program, ENCODER_LABEL, otherwise, 0);
    internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, first + (uint32_t)true_length);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)false_length);
    internal_instruction(program, ENCODER_LABEL, write, 0);
    internal_instruction(program, ENCODER_SYSCALL, 4, 0);
    program->extra_code_padding += 32;
    return true;
}

bool internal_linux32_print(InternalProgram *program, const Function *target, const Expression *value) {
    static const char root[] = "<rzc>/libraries/stdio/output/";
    if (strncmp(target->source_path, root, sizeof root - 1) != 0) {
        return false;
    }
    const char *name = target->source_path + sizeof root - 1;
    if (value == NULL) {
        if (strcmp(name, "linux/print_line.rz") == 0) {
            return internal_print_literal(program, "", 0);
        }
        return strcmp(name, "flush_output.rz") == 0;
    }
    bool newline = strncmp(name, "print_", 6) == 0;
    if (!newline && strncmp(name, "write_", 6) != 0) {
        return false;
    }
    name += 6;
    if (strcmp(name, "bool.rz") == 0) {
        return internal_linux32_value(program, value, TYPE_BOOL) && write_boolean(program, newline);
    }
    if (strcmp(name, "char.rz") == 0) {
        if (!internal_linux32_value(program, value, TYPE_CHAR)) {
            return false;
        }
        internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        if (newline) {
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 10);
            internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 1);
            internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        }
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, newline ? 2 : 1);
        internal_instruction(program, ENCODER_SYSCALL, 4, 0);
        program->extra_code_padding += 32;
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
        return true;
    }
    if (strcmp(name, "string.rz") == 0) {
        if (!internal_linux32_value(program, value, TYPE_STRING)) {
            return false;
        }
        if (!program->linux32_strlen_label) {
            program->linux32_strlen_label = internal_label(program);
        }
        internal_call(program, program->linux32_strlen_label);
        internal_instruction(program, ENCODER_SYSCALL, 4, 0);
        program->extra_code_padding += 32;
        return !newline || internal_print_literal(program, "", 0);
    }
    if (strcmp(name, "chars.rz") == 0) {
        if (!internal_linux32_array(program, value)) {
            return false;
        }
        internal_instruction(program, ENCODER_SYSCALL, 4, 0);
        program->extra_code_padding += 32;
        return !newline || internal_print_literal(program, "", 0);
    }
    if (strcmp(name, "formatted_text.rz") == 0 && !newline) {
        if (value->kind != EXPRESSION_STRING) {
            const Function *writer = program->runtime_libraries == NULL ? NULL :
                                     find_function(program->runtime_libraries, "arm64_write_formatted_text");
            if (writer == NULL || program->spills >= 32 || !internal_linux32_value(program, value, TYPE_STRING)) {
                return false;
            }
            internal_linux32_save(program, false);
            internal_call(program, internal_function_label(program, writer));
            program->spills--;
            internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
            return true;
        }
        size_t start = program->data.length;
        for (size_t index = 0; index < value->string.length; index++) {
            char ch = value->string.bytes[index];
            if (ch == 0) {
                break;
            }
            if (ch == '%' && index + 1 < value->string.length &&
                (value->string.bytes[index + 1] == '%' || value->string.bytes[index + 1] == 'n')) {
                ch = value->string.bytes[index + 1] == 'n' ? '\n' : '%';
                index++;
            }
            if (program->data.length >= INT_MAX) {
                return false;
            }
            text_append_bytes(&program->data, &ch, 1);
        }
        size_t out_len = program->data.length - start;
        if (out_len == 0) {
            return true;
        }
        internal_instruction(program, ENCODER_DATA_ADDRESS, ENCODER_RAX, (uint32_t)start);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, (uint32_t)out_len);
        internal_instruction(program, ENCODER_SYSCALL, 4, 0);
        program->extra_code_padding += 32;
        return true;
    }
    if (strcmp(name, "float.rz") == 0 || strcmp(name, "double.rz") == 0) {
        const Function *writer = program->runtime_libraries == NULL ? NULL :
                                 find_function(program->runtime_libraries, "arm64_write_real");
        if (writer == NULL || program->spills >= 30 || !internal_linux32_value(program, value, TYPE_DOUBLE)) {
            return false;
        }
        internal_linux32_push_wide(program);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, name[0] == 'f' ? 7 : 15);
        internal_linux32_save(program, false);
        internal_instruction(program, newline ? ENCODER_MOV_IMM : ENCODER_ZERO_REG32, ENCODER_RAX, newline ? 1 : 0);
        internal_linux32_save(program, false);
        internal_call(program, internal_function_label(program, writer));
        program->spills -= 3;
        internal_instruction(program, ENCODER_ADD_RSP, 0, 24);
        return true;
    }
    if (strcmp(name, "long.rz") == 0 || strcmp(name, "ulong.rz") == 0) {
        if (!is_integer(value->type)) {
            return false;
        }
        bool is_signed = strcmp(name, "long.rz") == 0 && type_info(value->type)->is_signed;
        uint32_t flags = (is_signed ? 1U : 0U) | (newline ? 2U : 0U);
        if (internal_linux32_wide(value->type)) {
            if (program->spills >= 32 || !internal_linux32_value(program, value, is_signed ? TYPE_LONG : TYPE_ULONG)) {
                return false;
            }
            if (!program->linux32_decimal64_label) {
                program->linux32_decimal64_label = internal_label(program);
            }
            if (!program->linux32_udiv64_label) {
                program->linux32_udiv64_label = internal_label(program);
            }
            if (!program->divide_fault_label) {
                program->divide_fault_label = internal_label(program);
            }
            internal_linux32_save(program, true);
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, flags);
            internal_call(program, program->linux32_decimal64_label);
            internal_instruction(program, ENCODER_ADD_RSP, 0, 8);
            program->spills--;
            return true;
        }
        if (!internal_linux32_expression(program, value)) {
            return false;
        }
        if (!program->decimal_label) {
            program->decimal_label = internal_label(program);
        }
        if (!program->linux32_udiv_label) {
            program->linux32_udiv_label = internal_label(program);
        }
        if (!program->divide_fault_label) {
            program->divide_fault_label = internal_label(program);
        }
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, flags);
        internal_call(program, program->decimal_label);
        return true;
    }
    return false;
}

void internal_linux32_io(InternalProgram *program) {
    if (program->linux32_strlen_label) {
        int loop = internal_label(program);
        int done = internal_label(program);
        internal_instruction(program, ENCODER_LABEL, program->linux32_strlen_label, 0);
        internal_instruction(program, ENCODER_SUB_RSP, 0, 16);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_LABEL, loop, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_LINUX_LOAD, 0, 1);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, done, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 4);
        internal_instruction(program, ENCODER_JUMP, loop, 0);
        internal_instruction(program, ENCODER_LABEL, done, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADD_RSP, 0, 16);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
    if (program->decimal_label) {
        int non_negative = internal_label(program);
        int digits = internal_label(program);
        int write_out = internal_label(program);
        internal_instruction(program, ENCODER_LABEL, program->decimal_label, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_SUB_RSP, 0, 48);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 20);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 28);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 1);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, non_negative, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_JUMP_IF, non_negative, ENCODER_LESS_EQUAL);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 28);
        internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_RCX, 0);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 16);
        internal_instruction(program, ENCODER_LABEL, non_negative, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 20);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 2);
        internal_instruction(program, ENCODER_LINUX_BINARY, LINUX32_AND, 0);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, digits, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 15);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 10);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 15);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        internal_instruction(program, ENCODER_LABEL, digits, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 16);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 10);
        internal_call(program, program->linux32_udiv_label);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RAX, 48);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 16);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, digits, ENCODER_NOT_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 28);
        internal_instruction(program, ENCODER_TEST_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_JUMP_IF, write_out, ENCODER_EQUAL);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 1);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 45);
        internal_instruction(program, ENCODER_LINUX_STORE, 0, 1);
        internal_instruction(program, ENCODER_LABEL, write_out, 0);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, 24);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 16);
        internal_instruction(program, ENCODER_SUB_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ADD_REG32, ENCODER_RAX, ENCODER_RCX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 32);
        internal_instruction(program, ENCODER_SYSCALL, 4, 0);
        program->extra_code_padding += 32;
        internal_instruction(program, ENCODER_ADD_RSP, 0, 48);
        internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
    }
}
#endif
