#include "codegen/assembly_section_syntax.h"

#include <string.h>

static const char *section_name(const char *line, size_t length) {
    if (length <= 7 || (!assembly_word_matches(line, "section", 7) && !assembly_word_matches(line, "segment", 7)) ||
        !assembly_section_space(line[7])) {
        return NULL;
    }
    return skip_assembly_section_space(line + 8, line + length);
}

static bool section_qualifier(AssemblySection section, const char *line, size_t width) {
    enum {
        CODE = 1u << ASSEMBLY_SECTION_TEXT,
        DATA = 1u << ASSEMBLY_SECTION_DATA,
        BSS = 1u << ASSEMBLY_SECTION_BSS,
        READONLY = 1u << ASSEMBLY_SECTION_READONLY
    };
    static const struct {
        const char *name;
        unsigned sections;
    } qualifiers[] = {
        {"progbits", CODE | DATA | READONLY}, {"nobits", BSS}, {"alloc", CODE | DATA | BSS | READONLY},
        {"exec", CODE}, {"noexec", DATA | BSS | READONLY}, {"write", DATA | BSS}, {"nowrite", CODE | READONLY},
        {"code", CODE}, {"text", CODE}, {"data", DATA}, {"bss", BSS}, {"rdata", READONLY},
    };
    for (size_t index = 0; index < sizeof qualifiers / sizeof *qualifiers; index++) {
        if ((qualifiers[index].sections & (1u << section)) != 0 && strlen(qualifiers[index].name) == width &&
            assembly_word_matches(line, qualifiers[index].name, width)) {
            return true;
        }
    }
    return false;
}

static bool section_attributes(AssemblySection section, const char *line, const char *end, unsigned *alignment) {
    for (line = skip_assembly_section_space(line, end); line < end; line = skip_assembly_section_space(line, end)) {
        const char *after = assembly_section_word_end(line, end);
        size_t width = (size_t)(after - line);
        if (width >= 6 && assembly_word_matches(line, "align=", 6)) {
            if (*alignment != 0) {
                return false;
            }
            const char *number = skip_assembly_section_space(line + 6, end);
            after = assembly_section_word_end(number, end);
            *alignment = assembly_section_alignment(number, after, 4096);
            if (*alignment == 0) {
                return false;
            }
        } else if (!section_qualifier(section, line, width)) {
            return false;
        }
        line = after;
    }
    return true;
}

static AssemblySection standard_section(const char *name, size_t width) {
    if (width == 5 && memcmp(name, ".text", 5) == 0) {
        return ASSEMBLY_SECTION_TEXT;
    }
    if (width == 5 && memcmp(name, ".data", 5) == 0) {
        return ASSEMBLY_SECTION_DATA;
    }
    if (width == 4 && memcmp(name, ".bss", 4) == 0) {
        return ASSEMBLY_SECTION_BSS;
    }
    if ((width == 7 && memcmp(name, ".rodata", 7) == 0) || (width == 6 && memcmp(name, ".rdata", 6) == 0)) {
        return ASSEMBLY_SECTION_READONLY;
    }
    return ASSEMBLY_SECTION_DEFAULT;
}

AssemblySection assembly_section(const char *line, size_t length, unsigned *alignment) {
    const char *end = line + length;
    const char *name = section_name(line, length);
    if (name == NULL) {
        return ASSEMBLY_SECTION_DEFAULT;
    }
    line = assembly_section_word_end(name, end);
    AssemblySection section = standard_section(name, (size_t)(line - name));
    unsigned requested = 0;
    if (section == ASSEMBLY_SECTION_DEFAULT || !section_attributes(section, line, end, &requested)) {
        return ASSEMBLY_SECTION_DEFAULT;
    }
    if (alignment != NULL) {
        *alignment = requested;
    }
    return section;
}

const char *read_named_assembly_section(const char *line, size_t length, AssemblyObjectSection *section) {
    const char *end = line + length;
    const char *name = section_name(line, length);
    if (name == NULL || name == end) {
        return NULL;
    }
    line = assembly_section_word_end(name, end);
    size_t width = (size_t)(line - name);
    if (standard_section(name, width) != ASSEMBLY_SECTION_DEFAULT) {
        return NULL;
    }
    for (const char *at = name; at < line; at++) {
        char ch = assembly_ascii_lower(*at);
        if (!(ch >= 'a' && ch <= 'z') && !(ch >= '0' && ch <= '9') && strchr("_.$@-", ch) == NULL) {
            return NULL;
        }
    }
    *section = (AssemblyObjectSection){.name = name, .name_length = width};
    return line;
}

bool assembly_elf_section(const char *line, size_t length, AssemblyObjectSection *section) {
    static const char *const reserved[] = {
        ".symtab", ".strtab", ".shstrtab", ".note.GNU-stack", ".note", ".lbss", ".tdata", ".tbss",
        ".init_array", ".fini_array", ".preinit_array"
    };
    const char *end = line + length;
    AssemblyObjectSection result;
    line = read_named_assembly_section(line, length, &result);
    if (line == NULL) {
        return false;
    }
    const char *name = result.name;
    size_t width = result.name_length;
    if (width >= 6 && memcmp(name, ".rela.", 6) == 0) {
        return false;
    }
    for (size_t index = 0; index < sizeof reserved / sizeof *reserved; index++) {
        if (strlen(reserved[index]) == width && memcmp(name, reserved[index], width) == 0) {
            return false;
        }
    }
    result.alignment = 1;
    result.flags = 2;
    if (width == 6 && memcmp(name, ".ldata", 6) == 0) {
        result.alignment = 4;
        result.flags |= 1;
    } else if (width == 8 && memcmp(name, ".lrodata", 8) == 0) {
        result.alignment = 4;
    } else if (width == 8 && memcmp(name, ".comment", 8) == 0) {
        result.flags = 0;
    }
    unsigned requested = 0;
    for (line = skip_assembly_section_space(line, end); line < end; line = skip_assembly_section_space(line, end)) {
        const char *after = assembly_section_word_end(line, end);
        width = (size_t)(after - line);
        if (width >= 6 && assembly_word_matches(line, "align=", 6)) {
            const char *number = skip_assembly_section_space(line + 6, end);
            after = assembly_section_word_end(number, end);
            unsigned alignment = assembly_section_alignment(number, after, 4096);
            if (alignment == 0) {
                return false;
            }
            if (alignment > requested) {
                requested = alignment;
            }
        } else if (width == 8 && assembly_word_matches(line, "progbits", 8)) {
            line = after;
            continue;
        } else if (width == 8 && assembly_word_matches(line, "readonly", 8)) {
            result.flags &= ~1u;
        } else {
            static const char *const flags[] = {"write", "alloc", "exec"};
            bool clear = width >= 2 && assembly_word_matches(line, "no", 2);
            const char *flag = line + (clear ? 2 : 0);
            unsigned bit = 0;
            while (bit < sizeof flags / sizeof *flags &&
                   (strlen(flags[bit]) != (size_t)(after - flag) || !assembly_word_matches(flag, flags[bit], (size_t)(after - flag)))) {
                bit++;
            }
            if (bit == sizeof flags / sizeof *flags) {
                return false;
            }
            result.flags = clear ? result.flags & ~(1u << bit) : result.flags | (1u << bit);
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
