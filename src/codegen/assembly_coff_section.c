#include "codegen/assembly_section_syntax.h"

#include <string.h>

bool assembly_coff_section(const char *line, size_t length, AssemblyObjectSection *section) {
    const char *end = line + length;
    AssemblyObjectSection result;
    line = read_named_assembly_section(line, length, &result);
    if (line == NULL) {
        return false;
    }
    enum { CODE = 0x60000020, READONLY = 0x40000040 };
    const unsigned data = 0xc0000040u;
    result.flags = CODE;
    result.alignment = 16;
    if (result.name_length == 6 && memcmp(result.name, ".pdata", 6) == 0) {
        result.flags = READONLY;
        result.alignment = 4;
    } else if (result.name_length == 6 && memcmp(result.name, ".xdata", 6) == 0) {
        result.flags = READONLY;
        result.alignment = 8;
    }
    unsigned requested = 0;
    for (line = skip_assembly_section_space(line, end); line < end; line = skip_assembly_section_space(line, end)) {
        const char *after = assembly_section_word_end(line, end);
        size_t width = (size_t)(after - line);
        if (width >= 6 && assembly_word_matches(line, "align=", 6)) {
            const char *number = skip_assembly_section_space(line + 6, end);
            after = assembly_section_word_end(number, end);
            requested = assembly_section_alignment(number, after, 8192);
            if (requested == 0) {
                return false;
            }
        } else if (width == 4 && (assembly_word_matches(line, "code", 4) || assembly_word_matches(line, "text", 4))) {
            result.flags = CODE;
            result.alignment = 16;
        } else if (width == 4 && assembly_word_matches(line, "data", 4)) {
            result.flags = data;
            result.alignment = 4;
        } else if (width == 5 && assembly_word_matches(line, "rdata", 5)) {
            result.flags = READONLY;
            result.alignment = 8;
        } else {
            return false;
        }
        line = after;
    }
    if (requested != 0) {
        result.alignment = requested;
        result.explicit_alignment = true;
    }
    if (section != NULL) {
        *section = result;
    }
    return true;
}
