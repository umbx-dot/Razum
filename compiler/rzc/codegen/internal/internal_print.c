#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool internal_print(InternalProgram *program, const Expression *call) {
    const Function *target = call->call.target;
    const Expression *argument = call->call.arguments.count == 1 ? LIST_AT(call->call.arguments, Expression, 0) : NULL;
    if ((program->cpu == TARGET_CPU_ARM64 || program->cpu == TARGET_CPU_RISCV64
#ifdef RAZUM_LINUX32_ENCODER
         || linux32_cpu(program->cpu)
#endif
        ) && call->call.is_print_sequence) {
        for (int index = 0; index < call->call.arguments.count; index++) {
            if (!internal_print(program, LIST_AT(call->call.arguments, Expression, index))) {
                return false;
            }
        }
        return true;
    }
    if (call->call.callee != NULL || target == NULL) {
        return false;
    }
    if (argument != NULL && argument->kind == EXPRESSION_STRING && argument->type == TYPE_STRING &&
        strcmp(target->source_path, "<rzc>/libraries/stdio/output/print_string.rz") == 0) {
        const char *end = memchr(argument->string.bytes, 0, argument->string.length);
        size_t length = end == NULL ? argument->string.length : (size_t)(end - argument->string.bytes);
#ifdef RAZUM_ARM64_ENCODER
        if (program->cpu == TARGET_CPU_ARM64) {
            internal_arm64_output_lock(program, true, false);
            bool printed = internal_print_literal(program, argument->string.bytes, length);
            internal_arm64_output_lock(program, false, false);
            return printed;
        }
#endif
#ifdef RAZUM_RISCV64_ENCODER
        if (program->cpu == TARGET_CPU_RISCV64) {
            internal_riscv64_output_lock(program, true, false);
            bool printed = internal_print_literal(program, argument->string.bytes, length);
            internal_riscv64_output_lock(program, false, false);
            return printed;
        }
#endif
        return internal_print_literal(program, argument->string.bytes, length);
    }
#ifdef RAZUM_RISCV64_ENCODER
    if (program->cpu == TARGET_CPU_RISCV64) {
        return internal_riscv64_print(program, target, argument);
    }
#endif
#ifdef RAZUM_LINUX32_ENCODER
    if (linux32_cpu(program->cpu)) {
        return internal_linux32_print(program, target, argument);
    }
#endif
#ifdef RAZUM_ARM64_ENCODER
    return program->cpu == TARGET_CPU_ARM64 && internal_arm64_print(program, target, argument);
#else
    return false;
#endif
}
#endif
