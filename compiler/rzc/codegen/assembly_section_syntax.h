#pragma once

#include "codegen/codegen.h"

static inline bool assembly_section_space(char value) {
    return value == ' ' || value == '\t' || value == '\r';
}

static inline const char *skip_assembly_section_space(const char *line, const char *end) {
    while (line < end && assembly_section_space(*line)) {
        line++;
    }
    return line;
}

static inline const char *assembly_section_word_end(const char *line, const char *end) {
    while (line < end && !assembly_section_space(*line)) {
        line++;
    }
    return line;
}

static inline unsigned assembly_section_alignment(const char *line, const char *end, unsigned limit) {
    unsigned value = 0;
    for (; line < end && *line >= '0' && *line <= '9'; line++) {
        value = value * 10 + (unsigned)(*line - '0');
        if (value > limit) {
            return 0;
        }
    }
    return line == end && (value & (value - 1)) == 0 ? value : 0;
}

const char *read_named_assembly_section(const char *line, size_t length, AssemblyObjectSection *section);
