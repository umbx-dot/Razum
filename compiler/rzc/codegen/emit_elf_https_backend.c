#include "codegen/codegen.h"

#include <stddef.h>
#include <stdio.h>

#include "platform/helper_payload.h"

void emit_elf_https_backend(TextBuffer *output) {
    const unsigned char *data;
    size_t size = https_payload(TARGET_CPU_X64, &data);
    text_line(output, "");
    text_line(output, "elf@https_backend_start:");
    for (size_t offset = 0; offset < size; offset += 32) {
        size_t count = size - offset < 32 ? (size_t)(size - offset) : 32u;
        char bytes[sizeof("0x00,") * 32];
        size_t used = 0;
        for (size_t index = 0; index < count; index++) {
            used += (size_t)snprintf(bytes + used, sizeof bytes - used, "%s0x%02X", index == 0 ? "" : ",",
                                     (unsigned int)data[offset + index]);
        }
        text_line(output, "    db %s", bytes);
    }
    text_line(output, "elf@https_backend_end:");
}
