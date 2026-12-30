#include "codegen/internal/generated_assembly.h"
#include "codegen/linux_dyn/linux_dyn.h"
#include "codegen/uefi/uefi.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"

extern void linux_dyn_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label, int exit_index,
                                     bool arguments, bool void_main, bool environment);
extern TextBuffer linux_dyn_x64_convert_pe(const GeneratedAssembly *assembly, const TextBuffer *pe);

static bool parse_runtime_code(GeneratedAssembly *assembly, const TextBuffer *code) {
    if (assembly->object_sections.count == 0) {
        return parse_generated_lines(assembly, code->data, code->length);
    }
    size_t from = 0;
    for (int index = 0; index <= assembly->section_spans.count; index++) {
        const GeneratedSectionSpan *next = index == assembly->section_spans.count ? NULL : LIST_AT(assembly->section_spans, GeneratedSectionSpan, index);
        size_t to = next == NULL ? code->length : next->offset;
        GeneratedObjectSection *section = assembly->current_object_section;
        TextBuffer text = assembly->program.instructions;
        if (section != NULL) {
            assembly->program.instructions = section->instructions;
        }
        bool valid = from == to || parse_generated_lines(assembly, code->data + from, to - from);
        if (section != NULL) {
            section->instructions = assembly->program.instructions;
            assembly->program.instructions = text;
        }
        if (!valid) {
            return false;
        }
        assembly->current_object_section = next == NULL ? NULL : next->section;
        from = to;
    }
    for (int index = 0; index < assembly->object_sections.count; index++) {
        GeneratedObjectSection *section = LIST_AT(assembly->object_sections, GeneratedObjectSection, index);
        section->first_instruction = (int)(assembly->program.instructions.length / sizeof(EncoderInstruction));
        internal_instruction(&assembly->program, ENCODER_OBJECT_SECTION_START, section->index, 0);
        if (section->instructions.length != 0) {
            text_append_bytes(&assembly->program.instructions, section->instructions.data, section->instructions.length);
        }
        assembly->program.extra_code_padding += section->attributes.alignment - 1;
    }
    return true;
}

static bool all_labels_defined(const GeneratedAssembly *assembly) {
    for (int index = 0; index < assembly->labels.count; index++) {
        if (!LIST_AT(assembly->labels, GeneratedSymbol, index)->defined) {
            return false;
        }
    }
    return true;
}

static void release_generated_assembly(GeneratedAssembly *assembly) {
    free(assembly->runtime_constants.items);
    free(assembly->constants.items);
    free(assembly->declared_externals.items);
    free(assembly->referenced_externals.items);
    for (int index = 0; index < assembly->object_sections.count; index++) {
        free(LIST_AT(assembly->object_sections, GeneratedObjectSection, index)->instructions.data);
    }
    free(assembly->object_sections.items);
    free(assembly->section_spans.items);
    free(assembly->label_slots);
    free(assembly->labels.items);
    free(assembly->program.instructions.data);
    free(assembly->program.data.data);
}

static void pack_import_names(GeneratedAssembly *assembly) {
    for (int index = 0; index < assembly->imports->count; index++) {
        const char *name = LIST_AT(*assembly->imports, const char, index);
        text_append_bytes(&assembly->program.imports, name, strlen(name) + 1);
    }
}

TextBuffer encode_generated_functions(const TextBuffer *functions, const TextBuffer *data, Target target,
                                      bool window_program, bool arguments, bool void_main, bool flush, bool environment,
                                      const LinkResult *link, const PointerList *inputs) {
    bool windows = target == TARGET_WINDOWS;
    bool bsd = is_bsd_target(target);
    bool uefi = target == TARGET_UEFI;
    bool darwin = is_apple_target(target) || bsd;
    bool linux_dyn = is_linux_like(target) && link->imports.count > 0;
    PointerList darwin_imports = {0};
    int darwin_exit_index = -1;
    if (darwin) {
        for (int i = 0; i < link->imports.count; i++) {
            const char *name = LIST_AT(link->imports, const char, i);
            if (strcmp(name, "libSystem@_exit") == 0) {
                darwin_exit_index = i;
            }
            arena_list_push(&darwin_imports, (void *)name);
        }
        if (darwin_exit_index < 0) {
            darwin_exit_index = darwin_imports.count;
            arena_list_push(&darwin_imports, (void *)"libSystem@_exit");
        }
    }
    PointerList linux_imports = {0};
    int linux_exit_index = -1;
    if (linux_dyn) {
        bool uses_libc = false;
        for (int i = 0; i < link->imports.count; i++) {
            const char *name = LIST_AT(link->imports, const char, i);
            const char *sep = strchr(name, '@');
            if (sep != NULL) {
                const char *dll = arena_copy_text(name, (size_t)(sep - name));
                if (strcmp(linux_dyn_map_soname(dll), "libc.so.6") == 0) {
                    uses_libc = true;
                    if (strcmp(sep + 1, "exit") == 0) {
                        linux_exit_index = i;
                    }
                }
            }
            arena_list_push(&linux_imports, (void *)name);
        }
        if (uses_libc && linux_exit_index < 0) {
            linux_exit_index = linux_imports.count;
            arena_list_push(&linux_imports, (void *)"libc@exit");
        }
    }
    bool use_pe = windows || darwin || uefi || linux_dyn;
    GeneratedAssembly assembly = {
        .program = {.windows = use_pe, .android = target == TARGET_ANDROID, .darwin = darwin, .window_program = window_program,
                    .arguments = arguments && windows, .label_count = ENCODER_FUNCTION_LABEL},
        .imports = darwin ? &darwin_imports : linux_dyn ? &linux_imports : &link->imports, .inputs = inputs
    };
    if (!use_pe) {
        GeneratedOperand stack = {.kind = GENERATED_MEMORY, .reg = ENCODER_RSP, .width = 8};
        if (environment) {
            generated_modrm(&assembly.program, 0x8b, ENCODER_RAX, stack, 0, 0);
            GeneratedOperand entries = stack;
            entries.index = ENCODER_RAX + 1;
            entries.scale = 3;
            entries.displacement = 16;
            generated_modrm(&assembly.program, 0x8d, ENCODER_RAX, entries, 0, 0);
            GeneratedOperand slot = {.kind = GENERATED_MEMORY, .width = 8,
                                     .symbol = generated_label(&assembly, "rz@environment")->value + 1};
            generated_modrm(&assembly.program, 0x89, ENCODER_RAX, slot, 0, 0);
        }
        if (arguments) {
            generated_modrm(&assembly.program, 0x8b, ENCODER_RDX, stack, 0, 0);
            stack.displacement = 8;
            generated_modrm(&assembly.program, 0x8d, ENCODER_RCX, stack, 0, 0);
        }
        internal_instruction(&assembly.program, ENCODER_SUB_RSP, 0, 32);
    }
    int main_label = generated_label(&assembly, "$main")->value;
    int argument_label = assembly.program.arguments ? generated_label(&assembly, "rz@arguments")->value : -1;
    int flush_label = flush ? generated_label(&assembly, "rz@flush")->value : -1;
    bool imports_ready = !use_pe || generated_foreign_imports(&assembly);
    if (use_pe && assembly.program.import_symbols.length == 0 && link->units.count > (arguments ? 1 : 0)) {
        pack_import_names(&assembly);
    }
    if (uefi) {
        uefi_x64_emit_entry(&assembly, main_label, flush_label, arguments, void_main);
    } else if (linux_dyn) {
        linux_dyn_x64_emit_entry(&assembly, main_label, flush_label, linux_exit_index, arguments, void_main, environment);
    } else if (bsd) {
        bsd_x64_emit_entry(&assembly, main_label, flush_label, darwin_exit_index, arguments, void_main, environment);
    } else if (darwin) {
        darwin_x64_emit_entry(&assembly, main_label, flush_label, darwin_exit_index, arguments, void_main, environment);
    } else {
        internal_console_entry(&assembly.program, main_label, argument_label, flush_label);
    }
    TextBuffer runtime_code = {0};
    TextBuffer runtime_data = {0};
    TextBuffer runtime_bss = {0};
    TextBuffer runtime_readonly = {0};
    TextBuffer image = {0};
    if (imports_ready && generated_runtime(&assembly, &link->units, &runtime_code, &runtime_data, &runtime_bss, &runtime_readonly) &&
        parse_generated_lines(&assembly, functions->data, functions->length) &&
        parse_runtime_code(&assembly, &runtime_code) &&
        generated_data(&assembly, runtime_data.data, runtime_data.length) &&
        generated_data(&assembly, data->data, data->length) &&
        generated_bss(&assembly, &runtime_bss) && generated_readonly(&assembly, &runtime_readonly) &&
        all_labels_defined(&assembly)) {
        assembly.program.separate_data = assembly.program.data.length != 0 || runtime_bss.length != 0 || (use_pe && assembly.program.readonly);
        image = internal_image(&assembly.program, NULL, 0);
        if (uefi && image.data != NULL) {
            image = uefi_x64_convert_pe(&assembly, &image);
        } else if (linux_dyn && image.data != NULL) {
            image = linux_dyn_x64_convert_pe(&assembly, &image);
        } else if (bsd && image.data != NULL) {
            image = bsd_x64_convert_pe(&assembly, target, &image);
        } else if (darwin && image.data != NULL) {
            image = darwin_x64_convert_pe(&assembly, target, &image);
        }
    }
    free(runtime_code.data);
    free(runtime_data.data);
    free(runtime_bss.data);
    free(runtime_readonly.data);
    free(assembly.program.imports.data);
    free(assembly.program.import_libraries.data);
    free(assembly.program.import_symbols.data);
    release_generated_assembly(&assembly);
    return image;
}

TextBuffer encode_generated_object(const Program *program, const TextBuffer *wrappers, const TextBuffer *functions,
                                   const TextBuffer *data, const LinkResult *link, const char *shared_name, const PointerList *inputs) {
    bool windows = program->target == TARGET_WINDOWS;
    GeneratedAssembly assembly = {
        .program = {.windows = windows}, .imports = &link->imports, .inputs = inputs,
        .relocatable_object = shared_name == NULL
    };
    TextBuffer runtime_code = {0};
    TextBuffer runtime_data = {0};
    TextBuffer runtime_bss = {0};
    TextBuffer runtime_readonly = {0};
    TextBuffer image = {0};
    if (generated_runtime(&assembly, &link->units, &runtime_code, &runtime_data, &runtime_bss, &runtime_readonly) &&
        parse_generated_lines(&assembly, wrappers->data, wrappers->length) &&
        parse_generated_lines(&assembly, functions->data, functions->length) &&
        parse_runtime_code(&assembly, &runtime_code) &&
        generated_data(&assembly, runtime_data.data, runtime_data.length) &&
        generated_data(&assembly, data->data, data->length) &&
        generated_bss(&assembly, &runtime_bss) && generated_readonly(&assembly, &runtime_readonly) &&
        all_labels_defined(&assembly)) {
        image = internal_object_image(&assembly, program, shared_name);
    }
    free(runtime_code.data);
    free(runtime_data.data);
    free(runtime_bss.data);
    free(runtime_readonly.data);
    release_generated_assembly(&assembly);
    return image;
}

TextBuffer encode_generated_dll(const Program *program, const TextBuffer *entry, const TextBuffer *functions,
                                const TextBuffer *data, const LinkResult *link, const char *dll_name, const PointerList *inputs) {
    GeneratedAssembly assembly = {.program = {.windows = true}, .imports = &link->imports, .inputs = inputs};
    TextBuffer runtime_code = {0};
    TextBuffer runtime_data = {0};
    TextBuffer runtime_bss = {0};
    TextBuffer runtime_readonly = {0};
    TextBuffer image = {0};
    bool imports_ready = generated_foreign_imports(&assembly);
    if (assembly.program.import_symbols.length == 0) {
        pack_import_names(&assembly);
    }
    if (imports_ready && generated_runtime(&assembly, &link->units, &runtime_code, &runtime_data, &runtime_bss, &runtime_readonly) &&
        parse_generated_lines(&assembly, entry->data, entry->length) &&
        parse_generated_lines(&assembly, functions->data, functions->length) &&
        parse_runtime_code(&assembly, &runtime_code) &&
        generated_data(&assembly, runtime_data.data, runtime_data.length) &&
        generated_data(&assembly, data->data, data->length) &&
        generated_bss(&assembly, &runtime_bss) && generated_readonly(&assembly, &runtime_readonly) &&
        all_labels_defined(&assembly)) {
        image = internal_object_image(&assembly, program, dll_name);
    }
    free(runtime_code.data);
    free(runtime_data.data);
    free(runtime_bss.data);
    free(runtime_readonly.data);
    free(assembly.program.imports.data);
    free(assembly.program.import_libraries.data);
    free(assembly.program.import_symbols.data);
    release_generated_assembly(&assembly);
    return image;
}
#endif
