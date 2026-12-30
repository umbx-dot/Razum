#include "codegen/codegen.h"

#include <stdlib.h>
#include <string.h>

#include "analysis/analysis.h"
#include "codegen/assembly_macros.h"
#include "codegen/internal/generated_assembly.h"
#include "codegen/uefi/uefi.h"
#include "common/diagnostics.h"
#include "linking/linking.h"
#include "platform/helper_payload.h"

static void reserve_global_strings(ProgramContext *context, const Program *program) {
    for (int index = 0; index < program->globals.count; index++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (variable->type == TYPE_STRING && (variable->is_exported || variable->symbol->is_used)) {
            const Expression *initial = variable->initial;
            variable->string_index = initial != NULL
                ? string_constant_index(context, initial->string.bytes, initial->string.length)
                : string_constant_index(context, "", 0);
        }
    }
}

static bool main_is_void(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_library && strcmp(function->name, "main") == 0) {
            return function->return_type == TYPE_VOID;
        }
    }
    return false;
}

static bool main_takes_arguments(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_library && strcmp(function->name, "main") == 0) {
            return function->parameters.count > 0;
        }
    }
    return false;
}

extern void emit_call_set_sysv_abi(bool enabled);

static bool has_used_externs(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (function->is_used && function->extern_dll != NULL) {
            return true;
        }
    }
    return false;
}

static void require_no_externs(const Program *program) {
    for (int index = 0; index < program->functions.count; index++) {
        const Function *function = LIST_AT(program->functions, Function, index);
        if (function->is_used && function->extern_dll != NULL) {
            diagnostic_source_path = function->source_path;
            compile_error(function->line, function->column, "'%s' comes from %s.dll, which exists only on Windows; Linux programs cannot call it",
                          function->name, function->extern_dll);
        }
    }
}

char *emit_program(const Program *program, const PointerList *units, const char *dll_name, const char *shared_name,
                   bool has_dll_main, bool object, bool keep_assembly, TextBuffer *binary, PointerList *assembly_inputs) {
    bool is_dll = dll_name != NULL;
    bool is_linux = is_linux_like(program->target);
    bool is_bsd = is_bsd_target(program->target);
    bool is_uefi = program->target == TARGET_UEFI;
    bool is_darwin = is_apple_target(program->target) || is_bsd;
    if (is_uefi || (is_linux && object && has_used_externs(program))) {
        require_no_externs(program);
    }
    emit_call_set_sysv_abi(is_linux || is_darwin);
    ProgramContext context = {0};
    context.optimize = program->optimize;
    context.zen3 = program->zen3;
    context.elf_object = (is_linux || is_darwin) && object;
    TextBuffer functions = {0};
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (function->is_used && function->extern_dll == NULL) {
            emit_function(&context, function, &functions);
        }
    }
    if (program->optimize) {
        peephole_x64_assembly(&functions);
    }
    TextBuffer expanded = {0};
    AssemblyResolution resolution = {.inputs = assembly_inputs};
    if (!context.requires_legacy_inline_assembly && context.has_assembly_preprocessor &&
        !preprocess_assembly(&functions, &expanded, &resolution)) {
        context.requires_legacy_inline_assembly = true;
    }
    const TextBuffer *native_functions = expanded.data == NULL ? &functions : &expanded;
    reserve_global_strings(&context, program);
    bool takes_arguments = !is_dll && !object && main_takes_arguments(program);
    TextBuffer scanned = {0};
    text_line(&scanned, takes_arguments && !is_darwin && !is_uefi ? "    call rz@arguments" : "");
    if (is_uefi) {
        text_line(&scanned, "    mov rax, [rz@uefi_image_handle]");
        text_line(&scanned, "    mov rax, [rz@uefi_system_table]");
    }
    text_append_bytes(&scanned, native_functions->data, native_functions->length);
    PointerList available = {0};
    static const AsmUnit NO_LOCK = {
        .origin = "<rzc>/one thread", .text = "rz@lock_output:\nrz@unlock_output:\n    ret\n"
    };
    if (runs_on_one_thread(program, is_dll || object, true)) {
        arena_list_push(&available, (void *)&NO_LOCK);
        if (is_linux) {
            arena_list_push(&available, (void *)single_thread_linux_allocator());
        }
    }
    for (int index = 0; index < units->count; index++) {
        arena_list_push(&available, units->items[index]);
    }
#ifdef RAZUM_INTERNAL_ENCODER
    if (is_uefi) {
        uefi_x64_filter_units(&available);
    }
#endif
    LinkResult link = link_units(scanned.data, &available, !is_linux && !is_darwin && !is_uefi && !object, resolve_assembly_unit, &resolution);
    free(scanned.data);
    if (object && !is_darwin && link.imports.count > 0) {
        fatal_error("--object cannot use Windows imports: %s; call OS functions in the native host", LIST_AT(link.imports, const char, 0));
    }
    if (program->target != host_target() || host_cpu() != TARGET_CPU_X64) {
        const unsigned char *payload;
        if (assembly_links(&link.units, "rz@archive_image") && archive_payload(program->target, TARGET_CPU_X64, &payload) == 0) {
            fatal_error("the archive library needs the archive payload for the target operating system");
        }
        if (is_linux && assembly_links(&link.units, "rz@http_https_image") && https_payload(TARGET_CPU_X64, &payload) == 0) {
            fatal_error("Linux HTTPS needs the Linux HTTPS payload, which is not included in this compiler");
        }
    }
    TextBuffer data = {0};
    if (binary != NULL && !resolution.legacy && (resolution.defines.count != 0 || resolution.aliases.count != 0)) {
        emit_data_section(&data, &context, program);
        char *glue = emit_assembly_listing(program, &context, &functions, &link, takes_arguments, &data,
                                  dll_name, has_dll_main, object, false);
        resolution.legacy = assembly_macros_overlap(&resolution.defines, glue) ||
                            (!resolution.aliases_disabled && assembly_macros_overlap(&resolution.aliases, glue));
        free(glue);
    }
    context.requires_legacy_inline_assembly |= resolution.legacy;
    free(resolution.defines.items);
    free(resolution.aliases.items);
    free(resolution.contexts.items);
#ifdef RAZUM_INTERNAL_ENCODER
    bool keeps_environment = (is_linux || is_darwin) && assembly_links(&link.units, "rz@environment");
    if (binary != NULL && !is_dll && !object && !context.requires_legacy_inline_assembly &&
        generated_runtime_supported(&link, is_linux, true)) {
        if (data.data == NULL && (context.strings.count != 0 || context.numbers.count != 0 || program->globals.count != 0)) {
            emit_data_section(&data, &context, program);
        }
        *binary = encode_generated_functions(native_functions, &data, program->target,
                                             program->is_window_program, takes_arguments, main_is_void(program),
                                             assembly_links(&link.units, "rz@flush"), keeps_environment, &link, assembly_inputs);
    }
    if (binary != NULL && is_dll && !context.requires_legacy_inline_assembly &&
        generated_runtime_supported(&link, false, true)) {
        TextBuffer entry = {0};
        emit_dll_entry_point(&entry, assembly_links(&link.units, "rz@flush"), has_dll_main);
        if (data.data == NULL) {
            emit_data_section(&data, &context, program);
        }
        *binary = encode_generated_dll(program, &entry, native_functions, &data, &link, dll_name, assembly_inputs);
        free(entry.data);
    }
#else
    (void)binary;
    (void)shared_name;
    (void)keep_assembly;
#endif
#ifdef RAZUM_INTERNAL_ENCODER
    if (object) {
        if (binary != NULL && !keeps_environment && !context.requires_legacy_inline_assembly &&
            generated_runtime_supported(&link, is_linux, false)) {
            TextBuffer wrappers = {0};
            if (is_linux || is_darwin) {
                emit_elf_object_wrappers(&wrappers, program, false);
            }
            if (data.data == NULL) {
                emit_data_section(&data, &context, program);
            }
            if (is_bsd && shared_name != NULL) {
                *binary = encode_bsd_x64_shared(program, &wrappers, native_functions, &data, &link, shared_name, assembly_inputs);
            } else if (is_darwin && shared_name != NULL) {
                *binary = encode_generated_dylib(program, &wrappers, native_functions, &data, &link, shared_name, assembly_inputs);
            } else {
                *binary = encode_generated_object(program, &wrappers, native_functions, &data, &link, shared_name, assembly_inputs);
            }
            free(wrappers.data);
        }
    }
#endif
    free(expanded.data);
    char *listing = NULL;
    if (binary == NULL || binary->data == NULL || keep_assembly) {
        listing = emit_assembly_listing(program, &context, &functions, &link, takes_arguments, &data, dll_name, has_dll_main, object, true);
    }
    free(functions.data);
    free(data.data);
    return listing;
}
