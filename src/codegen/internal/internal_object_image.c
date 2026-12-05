#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"

static bool external_symbols(const GeneratedAssembly *assembly, TextBuffer *symbols, TextBuffer *names) {
    for (int index = 0; index < assembly->referenced_externals.count; index++) {
        const char *name = LIST_AT(assembly->referenced_externals, GeneratedExternal, index)->name;
        if (names->length > INT_MAX) {
            return false;
        }
        for (int label = 0; label < assembly->labels.count; label++) {
            const char *defined = LIST_AT(assembly->labels, GeneratedSymbol, label)->name;
            if (strcmp(defined + (*defined == '$'), name) == 0) {
                return false;
            }
        }
        EncoderObjectSymbol symbol = {.label = -1, .name = (int32_t)names->length};
        text_append_bytes(symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(names, name, strlen(name) + 1);
    }
    return true;
}

static bool append_export(GeneratedAssembly *assembly, TextBuffer *symbols, TextBuffer *names, const char *label,
                          const char *name, int size, int section) {
    GeneratedSymbol *target = generated_label(assembly, label);
    if (target == NULL || !target->defined || names->length > INT_MAX) {
        return false;
    }
    for (int index = 0; index < assembly->referenced_externals.count; index++) {
        if (strcmp(LIST_AT(assembly->referenced_externals, GeneratedExternal, index)->name, name) == 0) {
            return false;
        }
    }
    EncoderObjectSymbol symbol = {.label = target->value, .name = (int32_t)names->length, .size = size, .section = section};
    text_append_bytes(symbols, (const char *)&symbol, sizeof symbol);
    text_append_bytes(names, name, strlen(name) + 1);
    return true;
}

static bool dll_exports(GeneratedAssembly *assembly, const Program *program, TextBuffer *symbols, TextBuffer *names) {
    size_t capacity = (size_t)program->functions.count + (size_t)program->globals.count + 1;
    const char **exports = arena_alloc(capacity * sizeof *exports);
    int count = collect_exports(program, exports);
    for (int index = 0; index < count; index++) {
        TextBuffer label = {0};
        text_append(&label, "$");
        text_append(&label, exports[index]);
        bool ok = append_export(assembly, symbols, names, label.data, exports[index], 0, 0);
        free(label.data);
        if (!ok) {
            return false;
        }
    }
    return true;
}

static bool export_symbols(GeneratedAssembly *assembly, const Program *program, TextBuffer *symbols, TextBuffer *names) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (function->is_exported) {
            TextBuffer label = {0};
            text_append(&label, "$");
            text_append(&label, function->name);
            bool ok = append_export(assembly, symbols, names, label.data, function->name, 0, 1);
            free(label.data);
            if (!ok) {
                return false;
            }
        }
    }
    for (int index = 0; index < program->globals.count; index++) {
        const GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (variable->is_exported &&
            !append_export(assembly, symbols, names, variable->symbol->label, variable->name, shape_size(variable->shape), 2)) {
            return false;
        }
    }
    return true;
}

static int named_object_image(const GeneratedAssembly *assembly, uint8_t *image, size_t capacity,
                           int32_t *positions, const TextBuffer *symbols, const TextBuffer *names) {
    int count = assembly->object_sections.count;
    const InternalProgram *program = &assembly->program;
    EncoderObjectSection *sections = arena_alloc((size_t)count * sizeof *sections);
    int32_t *label_sections = arena_alloc((size_t)program->label_count * sizeof *label_sections);
    TextBuffer section_names = {0};
    for (int index = 0; index < count; index++) {
        const GeneratedObjectSection *section = LIST_AT(assembly->object_sections, GeneratedObjectSection, index);
        AssemblyObjectSection attributes = section->attributes;
        sections[index] = (EncoderObjectSection){.name = (int32_t)section_names.length, .name_length = (int32_t)attributes.name_length,
            .flags = (uint32_t)attributes.flags, .alignment = (int32_t)attributes.alignment, .first_instruction = section->first_instruction};
        text_append_bytes(&section_names, attributes.name, attributes.name_length);
    }
    for (int index = 0; index < assembly->labels.count; index++) {
        const GeneratedSymbol *label = LIST_AT(assembly->labels, GeneratedSymbol, index);
        label_sections[label->value] = label->object_section;
    }
    int size = rzc_encode_named_object(image, (int64_t)capacity, (EncoderInstruction *)program->instructions.data,
        (int64_t)(program->instructions.length / sizeof(EncoderInstruction)), (uint8_t *)program->data.data,
        (int64_t)program->data.length, positions, program->label_count, (EncoderObjectSymbol *)symbols->data,
        (int64_t)(symbols->length / sizeof(EncoderObjectSymbol)), (uint8_t *)names->data, (int64_t)names->length,
        sections, count, (uint8_t *)section_names.data, (int64_t)section_names.length, label_sections, program->label_count, program->windows);
    free(section_names.data);
    return size;
}

TextBuffer internal_object_image(GeneratedAssembly *assembly, const Program *source, const char *shared_name) {
    TextBuffer symbols = {0};
    TextBuffer names = {0};
    TextBuffer image = {0};
    const InternalProgram *program = &assembly->program;
    bool dll = program->windows && shared_name != NULL;
    bool valid = dll ? dll_exports(assembly, source, &symbols, &names) :
                 external_symbols(assembly, &symbols, &names) && export_symbols(assembly, source, &symbols, &names);
    if (valid) {
        size_t count = program->instructions.length / sizeof(EncoderInstruction);
        size_t symbol_count = symbols.length / sizeof(EncoderObjectSymbol);
        size_t soname_length = shared_name == NULL ? 0 : strlen(shared_name) + 1;
        uint64_t capacity = 2048 + 39 * (uint64_t)count + 24 * (uint64_t)symbol_count + program->data.length + names.length +
                            program->extra_code_padding;
        for (int index = 0; index < assembly->object_sections.count; index++) {
            const GeneratedObjectSection *section = LIST_AT(assembly->object_sections, GeneratedObjectSection, index);
            capacity += 159 + 2 * section->attributes.name_length + section->attributes.alignment;
        }
        if (shared_name != NULL) {
            capacity += 4096 + 8 * (uint64_t)symbol_count + soname_length;
        }
        size_t library_count = program->import_libraries.length / sizeof(EncoderPeLibrary);
        size_t import_count = program->import_symbols.length / sizeof(EncoderPeImport);
        if (import_count != 0) {
            capacity += internal_import_reserve(program, library_count, import_count);
        }
        if (capacity < INT_MAX) {
            uint8_t *bytes = arena_alloc((size_t)capacity);
            int32_t *positions = arena_alloc((size_t)program->label_count * sizeof *positions);
            EncoderInstruction *instructions = (EncoderInstruction *)program->instructions.data;
            uint8_t *data = (uint8_t *)program->data.data;
            EncoderObjectSymbol *exports = (EncoderObjectSymbol *)symbols.data;
            uint8_t *export_names = (uint8_t *)names.data;
            int size = assembly->object_sections.count != 0
                ? named_object_image(assembly, bytes, (size_t)capacity, positions, &symbols, &names)
                : import_count != 0
                ? rzc_encode_imported_dll(bytes, (int64_t)capacity, instructions, (int64_t)count, data, (int64_t)program->data.length,
                                          positions, program->label_count, exports, (int64_t)symbol_count, export_names,
                                          (int64_t)names.length, (uint8_t *)shared_name, (int64_t)soname_length,
                                          (EncoderPeLibrary *)program->import_libraries.data, (int64_t)library_count,
                                          (EncoderPeImport *)program->import_symbols.data, (int64_t)import_count,
                                          (uint8_t *)program->imports.data, (int64_t)program->imports.length, source->is_window_program)
                : dll ? rzc_encode_dll(bytes, (int64_t)capacity, instructions, (int64_t)count, data, (int64_t)program->data.length,
                                 positions, program->label_count, exports, (int64_t)symbol_count, export_names,
                                 (int64_t)names.length, (uint8_t *)shared_name, (int64_t)soname_length,
                                 (uint8_t *)program->imports.data, (int64_t)program->imports.length, source->is_window_program)
                : shared_name == NULL
                ? rzc_encode_object(bytes, (int64_t)capacity, instructions, (int64_t)count, data, (int64_t)program->data.length,
                                    positions, program->label_count, exports, (int64_t)symbol_count, export_names,
                                    (int64_t)names.length, program->windows)
                : rzc_encode_shared(bytes, (int64_t)capacity, instructions, (int64_t)count, data, (int64_t)program->data.length,
                                    positions, program->label_count, exports, (int64_t)symbol_count, export_names,
                                    (int64_t)names.length, (uint8_t *)shared_name, (int64_t)soname_length);
            if (size >= 0) {
                image = (TextBuffer){.data = (char *)bytes, .length = (size_t)size, .capacity = (size_t)capacity};
            }
        }
    }
    free(symbols.data);
    free(names.data);
    return image;
}
#endif
