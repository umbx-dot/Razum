#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>
#include <string.h>

bool internal_print(InternalProgram *program, const Expression *call) {
    const Function *target = call->call.target;
    const Expression *argument = call->call.arguments.count == 1 ? LIST_AT(call->call.arguments, Expression, 0) : NULL;
    if (call->call.callee != NULL || target == NULL || strcmp(target->source_path, "<rzc>/libraries/stdio/output/print_string.rz") != 0 ||
        argument == NULL || argument->kind != EXPRESSION_STRING || argument->type != TYPE_STRING) {
        return false;
    }
    const char *end = memchr(argument->string.bytes, 0, argument->string.length);
    size_t length = end == NULL ? argument->string.length : (size_t)(end - argument->string.bytes);
    if (program->windows && length > ENCODER_WINDOWS_LITERAL_LIMIT - 2) {
        return false;
    }
    size_t newline = program->windows ? 2 : 1;
    if (program->data.length >= INT_MAX - newline || length > INT_MAX - newline - program->data.length) {
        return false;
    }
    uint32_t offset = (uint32_t)program->data.length;
    text_append_bytes(&program->data, argument->string.bytes, length);
    text_append_bytes(&program->data, program->windows ? "\r\n" : "\n", newline);
    if (program->windows) {
        if (program->data.length >= INT_MAX - 2 * ENCODER_WINDOWS_LITERAL_LIMIT - 1) {
            return false;
        }
        if ((program->data.length & 1) != 0) {
            text_append_bytes(&program->data, "", 1);
        }
        size_t wide = program->data.length;
        if (!internal_utf16(&program->data, argument->string.bytes, length)) {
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
