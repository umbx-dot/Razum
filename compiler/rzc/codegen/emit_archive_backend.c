#include "codegen/codegen.h"

#include "platform/helper_payload.h"

void emit_archive_backend(TextBuffer *output, Target target) {
    const unsigned char *data = NULL;
    size_t size = archive_payload(target, TARGET_CPU_X64, &data);
    static const char hex[] = "0123456789abcdef";
    text_line(output, "archive@image_start:");
    for (size_t offset = 0; offset < size; offset += 32) {
        size_t count = size - offset < 32 ? size - offset : 32;
        char line[32 * 5];
        size_t used = 0;
        for (size_t index = 0; index < count; index++) {
            unsigned value = data[offset + index];
            if (index != 0) { line[used++] = ','; }
            line[used++] = '0';
            line[used++] = 'x';
            line[used++] = hex[value >> 4];
            line[used++] = hex[value & 15];
        }
        line[used] = '\0';
        text_line(output, "    db %s", line);
    }
    text_line(output, "archive@image_end:");
}
