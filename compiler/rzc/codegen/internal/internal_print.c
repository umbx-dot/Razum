#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool internal_print(InternalProgram *program, const Expression *call) {
    const Function *target = call->call.target;
    const Expression *argument = call->call.arguments.count == 1 ? LIST_AT(call->call.arguments, Expression, 0) : NULL;
    if (call->call.callee != NULL || target == NULL || argument == NULL) {
        return false;
    }
#ifdef RAZUM_ARM64_ENCODER
    if (program->cpu == TARGET_CPU_ARM64 && internal_arm64_scalar(argument->type)) {
        return internal_arm64_print(program, target, argument);
    }
#endif
    if (strcmp(target->source_path, "<rzc>/libraries/stdio/output/print_string.rz") != 0 ||
        argument->kind != EXPRESSION_STRING || argument->type != TYPE_STRING) {
        return false;
    }
    const char *end = memchr(argument->string.bytes, 0, argument->string.length);
    size_t length = end == NULL ? argument->string.length : (size_t)(end - argument->string.bytes);
    return internal_print_literal(program, argument->string.bytes, length);
}
#endif
