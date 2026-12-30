#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "analysis/analysis.h"
#include "common/diagnostics.h"

static bool lower_failure(TargetCPU cpu, const Function *function, const char *reason) {
    if (cpu != TARGET_CPU_X64) {
        diagnostic_source_path = function->source_path;
#ifdef RAZUM_LINUX32_ENCODER
        if (linux32_cpu(cpu)) {
            compile_error(function->line, function->column, "cannot lower %s for Linux32: %s", function->name, reason);
        }
#endif
        compile_error(function->line, function->column, "cannot lower %s for Linux %s: %s", function->name,
                      cpu == TARGET_CPU_ARM64 ? "ARM64" : "RISC-V64", reason);
    }
    return false;
}

bool internal_lower_functions(InternalProgram *program, bool console) {
    bool arm64 = program->cpu == TARGET_CPU_ARM64;
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    for (int index = 0; index < program->functions.count; index++) {
        const InternalFunction *pending = LIST_AT(program->functions, InternalFunction, index);
        const Function *function = pending->function;
        bool signature = (function->return_type == TYPE_INT || function->return_type == TYPE_LONG ||
                          function->return_type == TYPE_VOID) &&
                         (function->parameters.count == 0 || program->arguments);
#ifdef RAZUM_ARM64_ENCODER
        if (arm64 && program->uefi && uefi_arm64_leaf(program, pending)) {
            continue;
        }
        if (arm64 && program->darwin && program->source_program != NULL &&
            is_bsd_target(program->source_program->target) && bsd_arm64_leaf(program, pending)) {
            continue;
        }
        if (arm64 && program->darwin && darwin_arm64_leaf(program, pending)) {
            continue;
        }
        if (arm64 && program->windows && !program->darwin && winarm64_leaf(program, pending)) {
            continue;
        }
        if (arm64 && (internal_linux_helper_leaf(program, pending) || internal_arm64_library_leaf(program, pending, console) ||
                      internal_arm64_thread_primitive(program, pending) || internal_arm64_crypto_leaf(program, pending, console))) {
            continue;
        }
        if (arm64 && function->return_type == TYPE_DOUBLE && function->parameters.count == 1) {
            Arm64FloatUnary operation = internal_arm64_math_unary(function);
            if (operation != ARM64_FLOAT_UNRECOGNIZED) {
                internal_instruction(program, ENCODER_LABEL, pending->label, 0);
                internal_arm64_float_unary(program, operation, ENCODER_ARM64_FLOAT0, ENCODER_ARM64_FLOAT0);
                internal_instruction(program, ENCODER_RET, 0, 0);
                continue;
            }
        }
        int locations[ENCODER_ARM64_ARGUMENT_SLOTS];
        if (arm64 && (!console || index != 0)) {
            signature = function->return_type == TYPE_VOID || internal_arm64_scalar(function->return_type) ||
                        managed_array(function->return_shape) || (owned_record(function->return_shape) &&
                        internal_arm64_storage(function->return_shape, false) >= 0);
        }
        if (arm64) {
            signature = signature && internal_arm64_parameters(function->parameters, false, locations, NULL) >= 0;
        }
        if (arm64 && signature && function->has_managed_values) {
            signature = internal_arm64_managed(function);
        }
#else
        (void)console;
#endif
#ifdef RAZUM_RISCV64_ENCODER
        if (riscv64 && program->darwin && program->source_program != NULL &&
            is_bsd_target(program->source_program->target) && bsd_riscv64_leaf(program, pending)) {
            continue;
        }
        if (riscv64 && (internal_linux_helper_leaf(program, pending) || internal_riscv64_library_leaf(program, pending) ||
                        internal_riscv64_thread_primitive(program, pending))) {
            continue;
        }
        if (riscv64 && function->return_type == TYPE_DOUBLE && function->parameters.count == 1 &&
            internal_riscv64_math_unary(program, pending)) {
            continue;
        }
        if (riscv64 && (!console || index != 0)) {
            signature = (internal_riscv64_scalar(function->return_type) || is_floating(function->return_type) ||
                         function->return_type == TYPE_VOID ||
                         (managed_array(function->return_shape) && internal_riscv64_array_width(function->return_shape) != 0) ||
                         (owned_record(function->return_shape) && internal_riscv64_storage(function->return_shape) >= 0));
        }
        if (riscv64) {
            signature = signature && internal_riscv64_parameter_slots(function->parameters, false, NULL, NULL) >= 0;
        }
#else
        (void)riscv64;
#endif
#ifdef RAZUM_LINUX32_ENCODER
        if (program->cpu == TARGET_CPU_I386 && program->windows && !program->darwin &&
            win32_full_leaf(program, pending)) {
            continue;
        }
        if (linux32_cpu(program->cpu) && internal_linux32_library_leaf(program, pending)) {
            continue;
        }
        if (linux32_cpu(program->cpu) && function->return_type == TYPE_DOUBLE && function->parameters.count == 1 &&
            internal_linux32_math_unary(program, pending)) {
            continue;
        }
        if (linux32_cpu(program->cpu) && (!console || index != 0)) {
            signature = internal_linux32_signature(function);
        }
#endif
        if (!signature || function->body == NULL || function->locals.count > 512) {
            return lower_failure(program->cpu, function, "unsupported signature or local layout");
        }
        program->function = function;
        program->frame = (function->locals.count * 4 + 15) & ~15;
#ifdef RAZUM_LINUX32_ENCODER
        if (linux32_cpu(program->cpu)) {
            program->frame = internal_linux32_slot(function, NULL);
            if (program->frame < 0) {
                return lower_failure(program->cpu, function, "unsupported local type or stack frame");
            }
        }
#endif
#ifdef RAZUM_RISCV64_ENCODER
        if (riscv64) {
            program->frame = internal_riscv64_slot(function, NULL);
            if (program->frame < 0 || (owned_record(function->return_shape) && program->frame > ENCODER_RISCV64_FRAME_MAX - 16)) {
                return lower_failure(program->cpu, function, "unsupported stack frame");
            }
            if (owned_record(function->return_shape)) {
                program->frame += 16;
            }
        }
#endif
#ifdef RAZUM_ARM64_ENCODER
        if (arm64) {
            program->frame = internal_arm64_slot(function, NULL);
            if (program->frame < 0) {
                return lower_failure(program->cpu, function, "unsupported stack frame");
            }
            if (owned_record(function->return_shape)) {
                program->frame += 16;
            }
        }
#endif
        internal_instruction(program, ENCODER_LABEL, pending->label, 0);
        if (program->cpu != TARGET_CPU_X64) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
        }
        if (program->frame != 0) {
            internal_instruction(program, ENCODER_SUB_RSP, 0, (uint32_t)program->frame);
        }
#ifdef RAZUM_RISCV64_ENCODER
        if (riscv64) {
            if (owned_record(function->return_shape)) {
                internal_instruction(program, ENCODER_STORE_STACK64, ENCODER_RISCV64_RESULT, (uint32_t)(program->frame - 8));
            }
            internal_riscv64_save_parameters(program);
        }
#endif
#ifdef RAZUM_ARM64_ENCODER
        if (arm64) {
            if (owned_record(function->return_shape)) {
                internal_arm64_stack(program, false, ENCODER_ARM64_RESULT, program->frame - 8, 8, false);
            }
            int slot = 0;
            for (int index = 0; index < function->parameters.count; index++) {
                const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
                int offset = internal_arm64_slot(function, parameter->symbol);
                unsigned size = parameter->symbol->is_reference ? 8U : (unsigned)type_info(parameter->type)->size;
                internal_arm64_parameter(program, locations[slot++], offset, size, false);
                if (parameter->symbol->length_label != NULL) {
                    internal_arm64_parameter(program, locations[slot++], offset + 8, 8, true);
                }
            }
        }
#endif
        InternalFlow flow = internal_statement(program, function->body);
        if (flow == INTERNAL_RETURNS) {
            continue;
        }
        if (flow == INTERNAL_CONTINUES && (function->return_type == TYPE_VOID || ((arm64 || riscv64) && ends_with_asm(function->body)))) {
#ifdef RAZUM_ARM64_ENCODER
            if (arm64 && (is_integer(function->return_type) || function->return_type == TYPE_BOOL)) {
                internal_arm64_narrow(program, function->return_type);
            }
#endif
#ifdef RAZUM_RISCV64_ENCODER
            if (riscv64 && (is_integer(function->return_type) || function->return_type == TYPE_BOOL)) {
                internal_riscv64_narrow(program, function->return_type);
            }
#endif
            internal_return(program, -1);
            continue;
        }
        return lower_failure(program->cpu, function, "unsupported function body");
    }
    return true;
}
#endif
