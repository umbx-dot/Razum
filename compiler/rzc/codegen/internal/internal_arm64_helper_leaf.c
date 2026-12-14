#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <limits.h>
#include <string.h>

#include "common/diagnostics.h"
#include "platform/helper_payload.h"

bool internal_arm64_helper_leaf(InternalProgram *program, const InternalFunction *entry) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    bool https = strcmp(function->source_path, "<rzc>/libraries/http/client/linux/http_https_image.rz") == 0;
    if (!https && strcmp(function->source_path, "<rzc>/libraries/archive/backend/image/archive_image.rz") != 0) {
        return false;
    }
    const unsigned char *data = NULL;
    size_t size = https ? https_payload(TARGET_CPU_ARM64, &data) : archive_payload(TARGET_LINUX, TARGET_CPU_ARM64, &data);
    bool optional = https && host_target() == TARGET_LINUX && host_cpu() == TARGET_CPU_ARM64;
    if ((size == 0 && !optional) || size > INT_MAX || program->data.length > (size_t)INT_MAX - size) {
        diagnostic_source_path = function->source_path;
        compile_error(function->line, function->column, "%s requires an embedded Linux ARM64 helper",
                      https ? "HTTPS client" : "archive library");
    }
    uint32_t offset = (uint32_t)program->data.length;
    if (size != 0) {
        text_append_bytes(&program->data, (const char *)data, size);
    }
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_arm64_immediate(program, ENCODER_RSI, size);
    internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RSI, ENCODER_RAX, 8);
    internal_instruction(program, size != 0 ? ENCODER_DATA_ADDRESS : ENCODER_ZERO_REG32, ENCODER_RAX, offset);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
