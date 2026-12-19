#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "checking/checking.h"

bool internal_arm64_input(InternalProgram *program, const Function *target) {
    static const char ROOT[] = "<rzc>/libraries/stdio/input/";
    if (strncmp(target->source_path, ROOT, sizeof ROOT - 1) != 0) {
        return false;
    }
    const char *name = target->source_path + sizeof ROOT - 1;
    if (strcmp(name, "read_double.rz") == 0) {
        const Function *reader = program->runtime_libraries == NULL ? NULL : find_function(program->runtime_libraries, "arm64_read_real");
        if (reader == NULL) {
            return false;
        }
        internal_call(program, internal_function_label(program, reader));
        return true;
    }
    bool byte = strcmp(name, "linux/read_input_byte.rz") == 0;
    bool line = strcmp(name, "read_input.rz") == 0;
    bool narrow = strcmp(name, "read_int.rz") == 0;
    if (!byte && !line && !narrow && strcmp(name, "read_long.rz") != 0) {
        return false;
    }
    if (program->read_input_byte_label == 0) {
        program->read_input_byte_label = internal_label(program);
    }
    if (byte) {
        internal_call(program, program->read_input_byte_label);
        return true;
    }
    if (program->read_input_line_label == 0) {
        program->read_input_line_label = internal_label(program);
    }
    if (line) {
        internal_call(program, program->read_input_line_label);
        internal_instruction(program, ENCODER_TEST_REG64, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_ARM64_SET_CONDITION, ENCODER_RAX, ENCODER_GREATER_EQUAL);
        return true;
    }
    if (program->read_integer_label == 0) {
        program->read_integer_label = internal_label(program);
    }
    internal_call(program, program->read_integer_label);
    if (narrow) {
        internal_arm64_narrow(program, TYPE_INT);
    }
    return true;
}
#endif
