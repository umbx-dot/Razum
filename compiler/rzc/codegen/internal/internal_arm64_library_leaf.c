#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

bool internal_arm64_library_leaf(InternalProgram *program, const InternalFunction *entry, bool console) {
    const Function *function = entry->function;
    if (!function->is_library) {
        return false;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/stdio/errors/write_error.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_ARM64_TEXT_LENGTH, 0, 0);
        if (program->arm64_sync_output) {
            internal_instruction(program, ENCODER_PUSH, ENCODER_LINK_REGISTER, 0);
            internal_arm64_output_lock(program, true, true);
        }
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_RSI, ENCODER_RAX);
        internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, 2);
        if (program->arm64_sync_output) {
            internal_call(program, ENCODER_WRITE_AGAIN);
            internal_arm64_output_lock(program, false, false);
            internal_instruction(program, ENCODER_POP, ENCODER_LINK_REGISTER, 0);
            internal_instruction(program, ENCODER_RET, 0, 0);
        } else {
            internal_instruction(program, ENCODER_JUMP, ENCODER_WRITE_AGAIN, 0);
        }
        program->writes = true;
        return true;
    }
    static const struct {
        const char *path;
        EncoderOperation operation;
    } leaves[] = {
        {"<rzc>/libraries/json/strings/json_ascii_end.rz", ENCODER_ARM64_JSON_ASCII_END},
        {"<rzc>/libraries/filesystem/file/file_copy_bytes.rz", ENCODER_ARM64_COPY_BYTES},
        {"<rzc>/libraries/http/memory/http_copy.rz", ENCODER_ARM64_COPY_BYTES},
        {"<rzc>/libraries/http/memory/http_find.rz", ENCODER_ARM64_FIND_BYTE},
        {"<rzc>/libraries/gui/render/linux/gui_fill_pixels.rz", ENCODER_ARM64_FILL_PIXELS},
        {"<rzc>/libraries/gui/wayland/linux/gui_wl_copy_pixels.rz", ENCODER_ARM64_COPY_PIXELS},
    };
    for (size_t index = 0; index < sizeof leaves / sizeof leaves[0]; index++) {
        if (strcmp(function->source_path, leaves[index].path) == 0) {
            internal_instruction(program, ENCODER_LABEL, entry->label, 0);
            internal_instruction(program, leaves[index].operation, 0, 0);
            return true;
        }
    }
    if (strcmp(function->source_path, "<rzc>/libraries/http/server/linux/http_signal_action.rz") == 0) {
        const uint32_t restart = UINT32_C(0x10000000);
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RSI, ENCODER_RAX, 8);
        internal_arm64_immediate(program, ENCODER_RCX, restart);
        internal_instruction_extra(program, ENCODER_ARM64_STORE_MEMORY, ENCODER_RCX, ENCODER_RAX, (8 << 5) | 8);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/linux/environment_entries.rz") == 0) {
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, console ? ENCODER_ARM64_GET_ENVIRONMENT : ENCODER_ZERO_REG32, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/linux/system_call.rz") == 0 ||
        strcmp(function->source_path, "<rzc>/libraries/linux/system_call6.rz") == 0) {
        int arguments = function->parameters.count - 1;
        internal_instruction(program, ENCODER_LABEL, entry->label, 0);
        internal_instruction(program, ENCODER_MOV_REG64, ENCODER_ARM64_RESULT, ENCODER_ARM64_FIRST_ARGUMENT);
        for (int index = 0; index < arguments; index++) {
            internal_instruction(program, ENCODER_MOV_REG64, ENCODER_ARM64_FIRST_ARGUMENT + index,
                                 ENCODER_ARM64_FIRST_ARGUMENT + index + 1);
        }
        for (int index = arguments; index < 6; index++) {
            internal_instruction(program, ENCODER_ZERO_REG32, ENCODER_ARM64_FIRST_ARGUMENT + index, 0);
        }
        internal_instruction(program, ENCODER_ARM64_SYSCALL, 0, 0);
        internal_instruction(program, ENCODER_RET, 0, 0);
        return true;
    }
    if (strcmp(function->source_path, "<rzc>/libraries/linux/read_clock.rz") != 0) {
        return false;
    }
    const int clock_gettime = 113;
    internal_instruction(program, ENCODER_LABEL, entry->label, 0);
    internal_instruction(program, ENCODER_MOV_IMM, ENCODER_ARM64_RESULT, clock_gettime);
    internal_instruction(program, ENCODER_ARM64_SYSCALL, 0, 0);
    internal_instruction(program, ENCODER_RET, 0, 0);
    return true;
}
#endif
