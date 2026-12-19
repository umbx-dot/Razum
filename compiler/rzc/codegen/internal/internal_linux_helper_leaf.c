#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <limits.h>
#include <string.h>

#include "common/diagnostics.h"
#include "platform/helper_payload.h"

bool internal_linux_helper_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    bool https = strcmp(function->source_path, "<rzc>/libraries/http/client/linux/http_https_image.rz") == 0;
    if (!https && strcmp(function->source_path, "<rzc>/libraries/archive/backend/image/archive_image.rz") != 0) {
        return false;
    }
    const unsigned char *data = NULL;
    size_t size = https ? https_payload(program->cpu, &data) : archive_payload(TARGET_LINUX, program->cpu, &data);
    bool optional = https && host_target() == TARGET_LINUX && host_cpu() == program->cpu;
    bool riscv64 = program->cpu == TARGET_CPU_RISCV64;
    if ((size == 0 && !optional) || size > INT_MAX || program->data.length > (size_t)INT_MAX - size) {
        diagnostic_source_path = function->source_path;
        compile_error(function->line, function->column, "%s requires an embedded Linux %s helper",
                      https ? "HTTPS client" : "archive library", riscv64 ? "RISC-V64" : "ARM64");
    }
    uint32_t offset = (uint32_t)program->data.length;
    if (size != 0) {
        text_append_bytes(&program->data, (const char *)data, size);
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    if (riscv64) {
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RSI, (uint32_t)size);
        internal_instruction_extra(program, ENCODER_RISCV64_STORE_MEMORY, ENCODER_RSI, ENCODER_RAX, 1);
    } else {
        internal_arm64_immediate(program, ENCODER_RSI, size);
        internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RSI, ENCODER_RAX, 8);
    }
    internal_instruction(program, size != 0 ? ENCODER_DATA_ADDRESS : ENCODER_ZERO_REG32, ENCODER_RAX, offset);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
