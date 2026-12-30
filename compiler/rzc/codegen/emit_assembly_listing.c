#include "codegen/codegen.h"

#include <string.h>

#include "common/diagnostics.h"
#include "linking/linking.h"

bool assembly_links(const PointerList *units, const char *label) {
    for (int index = 0; index < units->count; index++) {
        if (unit_defines(LIST_AT(*units, AsmUnit, index), label)) {
            return true;
        }
    }
    return false;
}

static void emit_units(TextBuffer *output, const PointerList *units, bool elf_object) {
    for (int index = 0; index < units->count; index++) {
        const AsmUnit *unit = LIST_AT(*units, AsmUnit, index);
        text_line(output, "");
        text_line(output, "; from %s", unit->origin);
        static const char suffix[] = ".data.asm";
        size_t length = strlen(unit->origin);
        bool data = elf_object && strncmp(unit->origin, "<rzc>/", 6) == 0 &&
                    length >= sizeof suffix - 1 && strcmp(unit->origin + length - (sizeof suffix - 1), suffix) == 0;
        if (data) {
            text_line(output, "section .data align=8");
        }
        text_append(output, unit->original == NULL ? unit->text : unit->original->text);
        if (data) {
            text_line(output, "section .text align=16");
        }
    }
}

static void append_data(TextBuffer *output, const TextBuffer *data, ProgramContext *context, const Program *program) {
    if (data->data != NULL) {
        text_append_bytes(output, data->data, data->length);
    } else {
        emit_data_section(output, context, program);
    }
}

static bool linked_section(const PointerList *units, AssemblySection section) {
    for (int index = 0; index < units->count; index++) {
        const AsmUnit *unit = LIST_AT(*units, AsmUnit, index);
        for (const char *line = unit->text; *line != '\0';) {
            size_t length = strcspn(line, "\n");
            size_t space = strspn(line, " \t");
            size_t ending = assembly_visible_length(line, length);
            while (ending > space && strchr(" \t\r", line[ending - 1]) != NULL) {
                ending--;
            }
            if (space < ending && assembly_section(line + space, ending - space, NULL) == section) {
                return true;
            }
            line += length + (line[length] == '\n');
        }
    }
    return false;
}

static void order_flat_data_sections(TextBuffer *output, bool has_readonly) {
    if (has_readonly) {
        text_append(output, "section .rodata follows=.text\nsection .rdata follows=.rodata\n"
                            "section .data follows=.rdata\n");
    } else {
        text_line(output, "section .data follows=.text");
    }
    text_append(output, "section .bss follows=.data\nsection .text\n");
}

static char *finish_linux_program(const Program *program, ProgramContext *context, const TextBuffer *functions, const LinkResult *link,
                                  bool takes_arguments, const TextBuffer *data, bool emit_bodies) {
    if (link->imports.count > 0 && program->target != TARGET_LINUX) {
        fatal_error("an asm block calls the Windows function %s, which Linux programs cannot call", LIST_AT(link->imports, const char, 0));
    }
    TextBuffer output = {0};
    bool has_readonly = linked_section(&link->units, ASSEMBLY_SECTION_READONLY);
    bool separate_endpoints = has_readonly || linked_section(&link->units, ASSEMBLY_SECTION_BSS);
    emit_elf_header(&output, separate_endpoints);
    if (separate_endpoints) {
        order_flat_data_sections(&output, has_readonly);
    }
    emit_linux_entry_point(&output, assembly_links(&link->units, "rz@flush"), takes_arguments, assembly_links(&link->units, "rz@environment"));
    if (emit_bodies) {
        text_append_bytes(&output, functions->data, functions->length);
        emit_units(&output, &link->units, false);
    }
    append_data(&output, data, context, program);
    if (assembly_links(&link->units, "rz@http_https_image")) {
        emit_elf_https_backend(&output);
    }
    if (assembly_links(&link->units, "rz@archive_image")) {
        emit_archive_backend(&output, TARGET_LINUX);
    }
    text_line(&output, "");
    text_line(&output, "    align 8, db 0");
    text_line(&output, "elf@end:");
    if (separate_endpoints) {
        text_append(&output, "section .data\nelf@file_end:\nsection .bss\nelf@memory_end:\n");
    }
    return output.data;
}

char *emit_assembly_listing(const Program *program, ProgramContext *context, const TextBuffer *functions,
                          const LinkResult *link, bool takes_arguments, const TextBuffer *data,
                          const char *dll_name, bool has_dll_main, bool object, bool emit_bodies) {
    bool is_linux = is_linux_like(program->target);
    bool is_dll = dll_name != NULL;
    bool keeps_environment = is_linux && assembly_links(&link->units, "rz@environment");
    if (is_linux && !object) {
        return finish_linux_program(program, context, functions, link, takes_arguments, data, emit_bodies);
    }
    TextBuffer output = {0};
    if (object) {
        if (context->elf_object) {
            if (keeps_environment || assembly_links(&link->units, "rz@http_https_image") ||
                assembly_links(&link->units, "rz@archive_image")) {
                fatal_error("this library requires the standalone Linux runtime entry point");
            }
            emit_elf_object_header(&output, program);
        } else {
            emit_coff_header(&output, program);
        }
        if (emit_bodies) {
            text_append_bytes(&output, functions->data, functions->length);
            emit_units(&output, &link->units, context->elf_object);
        }
        text_line(&output, "section .data align=8");
        append_data(&output, data, context, program);
        return output.data;
    }
    bool has_readonly = linked_section(&link->units, ASSEMBLY_SECTION_READONLY);
    bool separate_endpoints = has_readonly || linked_section(&link->units, ASSEMBLY_SECTION_BSS);
    emit_pe_header(&output, is_dll, program->is_window_program, separate_endpoints);
    if (separate_endpoints) {
        order_flat_data_sections(&output, has_readonly);
    }
    if (is_dll) {
        emit_dll_entry_point(&output, assembly_links(&link->units, "rz@flush"), has_dll_main);
    } else {
        emit_entry_point(&output, assembly_links(&link->units, "rz@flush"), takes_arguments);
    }
    if (emit_bodies) {
        text_append_bytes(&output, functions->data, functions->length);
        emit_units(&output, &link->units, false);
    }
    append_data(&output, data, context, program);
    if (assembly_links(&link->units, "rz@archive_image")) {
        emit_archive_backend(&output, TARGET_WINDOWS);
    }
    emit_import_section(&output, &link->imports);
    emit_export_section(&output, program, dll_name);
    emit_relocations(&output, context, is_dll);
    text_line(&output, "");
    text_line(&output, "    align 4, db 0");
    text_line(&output, "pe@image_end:");
    if (separate_endpoints) {
        text_append(&output, "section .data\n    align 4, db 0\npe@file_end:\nsection .bss\n    alignb 4\n"
                             "pe@memory_end:\npe@uninitialized_size equ pe@memory_end - $$\n");
    }
    return output.data;
}
