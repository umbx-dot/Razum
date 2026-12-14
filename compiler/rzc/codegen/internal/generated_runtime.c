#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"
#include "platform/helper_payload.h"

static bool embed_payload(GeneratedAssembly *assembly, TextBuffer *code, bool https) {
    const unsigned char *bytes = NULL;
    Target target = assembly->program.windows ? TARGET_WINDOWS : TARGET_LINUX;
    size_t length = https ? https_payload(TARGET_CPU_X64, &bytes) : archive_payload(target, TARGET_CPU_X64, &bytes);
    const char *entry = https ? "rz@http_https_image" : "rz@archive_image";
    const char *label = https ? "rz@http_https_payload" : "rz@archive_payload";
    if (!generated_blob(assembly, label, bytes, length)) {
        return false;
    }
    text_line(code, "%s:", entry);
    text_line(code, "    lea rax, [rel %s]", label);
    text_line(code, "    mov qword [rcx], %zu", length);
    text_line(code, "    ret");
    return true;
}

bool generated_runtime(GeneratedAssembly *assembly, const PointerList *units, TextBuffer *code, TextBuffer *data, TextBuffer *bss, TextBuffer *readonly) {
    for (int index = 0; index < units->count; index++) {
        const AsmUnit *unit = LIST_AT(*units, AsmUnit, index);
        if (!assembly->program.windows && strcmp(unit->origin, "<rzc>/libraries/program/assembly/linux/arguments.asm") == 0) {
            continue;
        }
        bool bundled = strncmp(unit->origin, "<rzc>/", 6) == 0;
        bool https = strcmp(unit->origin, generated_https_origin) == 0;
        if (https || strcmp(unit->origin, generated_archive_origin) == 0) {
            if (assembly->object_sections.count != 0) {
                mark_generated_section_span(assembly, NULL, code->length);
            }
            if (!embed_payload(assembly, code, https)) {
                return false;
            }
            continue;
        }
        AssemblySection section = ASSEMBLY_SECTION_DEFAULT;
        GeneratedObjectSection *named = NULL;
        bool needs_entry = false;
        for (const char *source = unit->text; *source != 0;) {
            size_t length = strcspn(source, "\n");
            size_t visible = assembly_visible_length(source, length);
            char line[512];
            if (visible >= sizeof line) {
                return false;
            }
            memcpy(line, source, visible);
            line[visible] = 0;
            char *start = generated_trim(line);
            unsigned alignment = 0;
            AssemblySection selection = assembly_ascii_lower(*start) == 's' ?
                assembly_section(start, strlen(start), &alignment) : ASSEMBLY_SECTION_DEFAULT;
            AssemblyObjectSection attributes;
            char *constant = strncmp(start, "rz@", 3) == 0 ? strstr(start, " equ ") : NULL;
            size_t label = strcspn(start, ": \t");
            if (selection != ASSEMBLY_SECTION_DEFAULT) {
                needs_entry |= selection == ASSEMBLY_SECTION_TEXT && section > ASSEMBLY_SECTION_TEXT;
                section = selection;
                named = NULL;
                if (alignment > assembly->section_alignment[section]) {
                    assembly->section_alignment[section] = alignment;
                }
            } else if (assembly->relocatable_object && !bundled && assembly_ascii_lower(*start) == 's' &&
                       (assembly->program.windows ? assembly_coff_section(start, strlen(start), &attributes) :
                                                    assembly_elf_section(start, strlen(start), &attributes))) {
                needs_entry |= section > ASSEMBLY_SECTION_TEXT;
                section = ASSEMBLY_SECTION_TEXT;
                named = register_generated_object_section(assembly, attributes);
            } else if (assembly->relocatable_object && !bundled && assembly_word_matches(start, "extern", 6) &&
                       (start[6] == ' ' || start[6] == '\t')) {
                if (!declare_generated_externals(assembly, start + 7)) {
                    return false;
                }
            } else if (constant != NULL) {
                uint64_t value;
                if (!generated_integer(constant + 5, &value) || value > INT32_MAX) {
                    return false;
                }
                GeneratedSymbol *symbol = arena_alloc(sizeof *symbol);
                symbol->name = arena_copy_text(start, (size_t)(constant - start));
                symbol->value = (int)value;
                list_push(&assembly->runtime_constants, symbol);
            } else if (*start != 0) {
                if (section == ASSEMBLY_SECTION_TEXT && needs_entry) {
                    if (strncmp(start, "rz@", 3) != 0 || start[label] != ':') {
                        return false;
                    }
                    needs_entry = false;
                }
                bool implicit_data = bundled && section == ASSEMBLY_SECTION_DEFAULT &&
                                     ((start[label] == ':' && *generated_trim(start + label + 1) != 0) ||
                                      strncmp(start, "align ", 6) == 0);
                TextBuffer *output = section == ASSEMBLY_SECTION_READONLY ? readonly :
                                     section == ASSEMBLY_SECTION_BSS ? bss :
                                     section == ASSEMBLY_SECTION_DATA || implicit_data ? data : code;
                if (output == code && assembly->object_sections.count != 0) {
                    mark_generated_section_span(assembly, named, code->length);
                }
                if (!bundled && start[label] == ':' && start[label + 1] != '\0') {
                    text_line(output, "%.*s", (int)label + 1, start);
                    start = generated_trim(start + label + 1);
                }
                text_line(output, "%s", start);
            }
            source += length + (source[length] == '\n');
        }
        if (section > ASSEMBLY_SECTION_TEXT) {
            return false;
        }
    }
    unsigned code_alignment = assembly->section_alignment[ASSEMBLY_SECTION_TEXT];
    if (code_alignment > 1) {
        internal_instruction_extra(&assembly->program, ENCODER_CODE_ALIGN, (int)code_alignment, 0, ENCODER_SECTION_ALIGNMENT);
        assembly->program.extra_code_padding += code_alignment - 1;
    }
    unsigned data_alignment = assembly->section_alignment[ASSEMBLY_SECTION_DATA];
    if (data_alignment > 8) {
        internal_instruction(&assembly->program, ENCODER_DATA_ALIGNMENT, (int)data_alignment, 0);
        assembly->program.extra_code_padding += data_alignment - 8;
    }
    return true;
}
#endif
