#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codegen/codegen.h"
#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "common/version_option.h"
#include "driver/driver.h"
#include "format/format.h"
#include "lsp/lsp.h"
#include "migrate/migrate.h"
#include "platform/filesystem.h"
#include "platform/process.h"
#include "project/batch_format.h"
#include "verify/verify.h"

static void write_output(const char *path, const char *text) {
    if (!write_file(path, text, strlen(text))) {
        fatal_error("cannot write %s", path);
    }
}

static const char *temporary_output_path(const char *output_path, const char *extension) {
    size_t size = strlen(output_path) + 32;
    char *path = arena_alloc(size);
    snprintf(path, size, "%s.rzc-%ld%s", output_path, process_id(), extension);
    return path;
}

static const char *file_name_of(const char *path) {
    const char *name = path;
    for (const char *cursor = path; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            name = cursor + 1;
        }
    }
    return name;
}

static void check_output_paths(const Options *options, const PointerList *assembly_inputs,
                               const char *const *outputs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const char *path = outputs[index];
        if (path == NULL) {
            continue;
        }
        if ((!options->read_stdin && strcmp(options->source_path, path) == 0) ||
            same_file(options->source_path, path)) {
            fatal_error("output %s would overwrite the source; choose a different -o path", path);
        }
        for (int input = 0; input < assembly_inputs->count; input++) {
            const char *include = LIST_AT(*assembly_inputs, AssemblyInclude, input)->path;
            if (strcmp(include, path) == 0 || same_file(include, path)) {
                fatal_error("output %s would overwrite an assembly include; choose a different -o path", path);
            }
        }
        for (size_t other = 0; other < index; other++) {
            if (outputs[other] != NULL && (strcmp(outputs[other], path) == 0 || same_file(outputs[other], path))) {
                fatal_error("multiple outputs would overwrite %s; choose a different -o path", path);
            }
        }
    }
}

static int run_output(const Options *options, const char *output_path) {
    if (!options->run) {
        return 0;
    }
    const char *arguments[] = {output_path, NULL};
    int exit_code = run_process(arguments, NULL);
    if (exit_code < 0) {
        fatal_error("cannot start %s", output_path);
    }
    return exit_code;
}

static void release_compiled_output(CompiledProgram *compiled) {
    free((void *)compiled->assembly);
    free((void *)compiled->definitions);
    free((void *)compiled->header);
    free(compiled->inputs.data);
    free(compiled->assembly_inputs.items);
}

int compile_command(int argc, char **argv, const char *receipt_path) {
    Options options;
    if (!parse_options(argc, argv, &options)) {
        return 2;
    }
    if (options.help) {
        return 0;
    }
    if (options.show_source != NULL) {
        return print_embedded_source(options.show_source) ? 0 : 1;
    }
    size_t length = 0;
    const char *source = read_source(&options, &length);
    if (options.format_only) {
        char *formatted = format_razum_source(source, length);
        if (options.output_path != NULL) {
            write_output(options.output_path, formatted);
        } else if (options.format_write && !options.read_stdin) {
            write_output(options.source_path, formatted);
        } else {
            fputs(formatted, stdout);
        }
        free(formatted);
        return 0;
    }
    if (options.migrate_v4) {
        char *migrated = migrate_v4_source(options.source_path, source, length);
        if (migrated == NULL) {
            return 1;
        }
        if (options.output_path != NULL) {
            write_output(options.output_path, migrated);
        } else {
            fputs(migrated, stdout);
        }
        free(migrated);
        return 0;
    }
    if (options.symbols) {
        print_symbols(analyze_source(options.source_path, source, length, options.target, options.cpu).program);
        return diagnostic_count > 0 ? 1 : 0;
    }
    if (options.verify_only) {
        LoadedProgram analyzed = analyze_source(options.source_path, source, length, options.target, options.cpu);
        if (diagnostic_count > 0) {
            return 1;
        }
        return verify_program(analyzed.program, options.verify_json);
    }
    if (options.test_only) {
        return run_source_tests(&options, source, length);
    }
    if (options.test_build) {
        if (run_source_tests(&options, source, length) != 0) {
            return 1;
        }
    }
    bool windows = options.target == TARGET_WINDOWS;
    bool apple = is_apple_target(options.target);
    if (options.dll && !windows) {
        fatal_error("--dll makes a Windows DLL; use --shared for a shared library (.so / .dylib)");
    }
    if (options.shared && windows) {
        options.dll = true;
    }
    bool shared_elf = options.shared && !windows;
    bool object_code = options.object || shared_elf;
    const char *extension = is_wasm_cpu(options.cpu) ? ".wasm"
                          : options.target == TARGET_UEFI ? ".efi"
                          : options.dll ? ".dll"
                          : shared_elf ? (apple ? ".dylib" : ".so")
                          : options.object ? (windows ? ".obj" : ".o")
                          : (windows ? ".exe" : "");
    const char *output_path = options.output_path != NULL ? options.output_path
                                                          : replace_extension(options.source_path, extension);
    bool use_encoder = !options.asm_only;
    const char *receipt = use_encoder && !options.read_stdin && !options.check_only ? receipt_path : NULL;
    bool trace_inputs = receipt != NULL && receipt[0] != '\0';
    const char *artifact_name = file_name_of(output_path);
    CompiledProgram compiled = compile_source(options.source_path, source, length, options.target, options.cpu, options.check_only,
                                              options.dll ? artifact_name : NULL, shared_elf ? artifact_name : NULL,
                                              options.window_program,
                                              options.optimize, options.zen3, object_code, use_encoder, options.keep_asm, trace_inputs,
                                              options.verify_build);
    if (options.check_only) {
        release_compiled_output(&compiled);
        return 0;
    }
#ifdef RAZUM_INTERNAL_ENCODER
    if (compiled.binary != NULL) {
        const char *temporary = temporary_output_path(output_path, ".tmp");
        const char *assembly_path = options.keep_asm ? replace_extension(output_path, ".asm") : NULL;
        const char *assembly_temporary = assembly_path != NULL ? temporary_output_path(assembly_path, ".tmp") : NULL;
        const char *header_path = object_code || options.dll ? replace_extension(output_path, ".h") : NULL;
        const char *header_temporary = header_path != NULL ? temporary_output_path(header_path, ".tmp") : NULL;
        const char *def_path = options.dll ? replace_extension(output_path, ".def") : NULL;
        const char *def_temporary = def_path != NULL ? temporary_output_path(def_path, ".tmp") : NULL;
        const char *outputs[] = {output_path, temporary, header_path, header_temporary, def_path, def_temporary,
                                 assembly_path, assembly_temporary, trace_inputs ? receipt : NULL};
        check_output_paths(&options, &compiled.assembly_inputs, outputs, sizeof outputs / sizeof outputs[0]);
        if (assembly_path != NULL && !publish_binary(assembly_path, assembly_temporary, compiled.assembly, strlen(compiled.assembly), false)) {
            fatal_error("cannot publish %s", assembly_path);
        }
        if (header_path != NULL && !publish_binary(header_path, header_temporary, compiled.header, strlen(compiled.header), false)) {
            fatal_error("cannot publish %s", header_path);
        }
        if (def_path != NULL && !publish_binary(def_path, def_temporary, compiled.definitions, strlen(compiled.definitions), false)) {
            fatal_error("cannot publish %s", def_path);
        }
        if (!publish_binary(output_path, temporary, compiled.binary, compiled.binary_length, !object_code)) {
            fatal_error("cannot publish %s", output_path);
        }
        if (trace_inputs && compiled.inputs.length > 0) {
            if (!write_file(receipt, compiled.inputs.data, compiled.inputs.length)) {
                fatal_error("cannot write %s", receipt);
            }
        }
        release_compiled_output(&compiled);
        return run_output(&options, output_path);
    }
#endif
    if (!options.asm_only) {
#ifdef RAZUM_INTERNAL_ENCODER
        fatal_error("Rasm cannot encode this program for %s. Use -S to inspect its assembly", windows ? "Windows" : "Linux");
#else
        fatal_error("this compiler was built without Rasm. Use -S to write an assembly listing");
#endif
    }
    size_t output_length = strlen(output_path);
    bool names_asm = output_length > 4 && strcmp(output_path + output_length - 4, ".asm") == 0;
    const char *asm_path = names_asm ? output_path : replace_extension(output_path, ".asm");
    const char *def_path = options.dll ? replace_extension(output_path, ".def") : NULL;
    const char *header_path = options.dll || object_code ? replace_extension(output_path, ".h") : NULL;
    const char *outputs[] = {asm_path, def_path, header_path};
    check_output_paths(&options, &compiled.assembly_inputs, outputs, sizeof outputs / sizeof outputs[0]);
    write_output(asm_path, compiled.assembly);
    if (options.dll) {
        write_output(def_path, compiled.definitions);
    }
    if (header_path != NULL) {
        write_output(header_path, compiled.header);
    }
    release_compiled_output(&compiled);
    return 0;
}

int main(int argc, char **argv) {
    if (version_option(argc, argv)) {
        puts("rzc " RAZUM_TOOL_VERSION);
        return 0;
    }
    if (argc >= 2 && (strcmp(argv[1], "doc") == 0 || strcmp(argv[1], "--doc") == 0)) {
        return print_doc_command(argc - 2, argv + 2);
    }
    if (argc >= 2 && (strcmp(argv[1], "lsp") == 0 || strcmp(argv[1], "--lsp") == 0)) {
        return rzc_run_lsp();
    }
    if (argc == 3 && strcmp(argv[1], RZ_BATCH_OPTION) == 0) {
        return compile_project_batch(argv[2]);
    }
    return compile_command(argc, argv, getenv("RZ_BUILD_INPUTS"));
}
