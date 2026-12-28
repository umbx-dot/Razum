#include "driver/driver.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "common/files.h"
#include "platform/filesystem.h"
#include "platform/process.h"

static bool is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

static void append_renamed_source(TextBuffer *out, const char *src, size_t len, bool inject_testing) {
    bool in_str = false;
    bool injected = !inject_testing;
    size_t i = 0;
    if (!injected) {
        const char *imp = strstr(src, "import");
        if (imp == NULL) {
            text_append(out, "import (\n    \"testing\"\n)\n");
            injected = true;
        }
    }
    while (i < len) {
        char c = src[i];
        if (!in_str && c == '/' && i + 1 < len && src[i + 1] == '/') {
            while (i < len && src[i] != '\n') {
                text_append_bytes(out, &src[i++], 1);
            }
            continue;
        }
        if (c == '"' && (i == 0 || src[i - 1] != '\\')) {
            in_str = !in_str;
            text_append_bytes(out, &c, 1);
            i++;
            continue;
        }
        if (!in_str && !injected && i + 6 <= len && memcmp(src + i, "import", 6) == 0 &&
            (i == 0 || !is_ident_char(src[i - 1])) && (i + 6 == len || !is_ident_char(src[i + 6]))) {
            size_t j = i + 6;
            while (j < len && (src[j] == ' ' || src[j] == '\t' || src[j] == '\r' || src[j] == '\n')) { j++; }
            if (j < len && src[j] == '(') {
                text_append_bytes(out, src + i, (j + 1) - i);
                text_append(out, "\n    \"testing\"\n");
                i = j + 1;
                injected = true;
                continue;
            }
        }
        if (!in_str && i + 4 <= len && memcmp(src + i, "func", 4) == 0 &&
            (i == 0 || !is_ident_char(src[i - 1])) && i + 4 < len && !is_ident_char(src[i + 4])) {
            size_t j = i + 4;
            while (j < len && (src[j] == ' ' || src[j] == '\t')) { j++; }
            if (j + 4 <= len && memcmp(src + j, "main", 4) == 0 && (j + 4 == len || !is_ident_char(src[j + 4]))) {
                size_t k = j + 4;
                while (k < len && (src[k] == ' ' || src[k] == '\t')) { k++; }
                if (k < len && src[k] == '(') {
                    text_append_bytes(out, src + i, j - i);
                    text_append(out, "__rz_user_main");
                    i = j + 4;
                    continue;
                }
            }
        }
        text_append_bytes(out, &c, 1);
        i++;
    }
}

int run_source_tests(const Options *options, const char *source, size_t length) {
    Target target = host_target();
    TargetCPU cpu = host_cpu();
    LoadedProgram analyzed = analyze_source(options->source_path, source, length, target, cpu);
    if (diagnostic_count > 0) {
        return 1;
    }
    const char *test_names[512];
    int test_count = 0;
    bool has_testing_import = false;
    for (int i = 0; i < analyzed.program->imports.count; i++) {
        const Import *imp = LIST_AT(analyzed.program->imports, Import, i);
        if (strcmp(imp->name, "testing") == 0) {
            has_testing_import = true;
            break;
        }
    }
    for (int i = 0; i < analyzed.program->functions.count; i++) {
        const Function *fn = LIST_AT(analyzed.program->functions, Function, i);
        if (fn->is_library || fn->is_prototype || fn->body == NULL || fn->parameters.count != 0) {
            continue;
        }
        if (strncmp(fn->name, "test_", 5) == 0 && test_count < 512) {
            test_names[test_count++] = fn->name;
        }
    }
    if (test_count == 0) {
        printf("No tests found in %s\n", options->source_path);
        return 0;
    }
    printf("Testing %s (%d test%s) ...\n", options->source_path, test_count, test_count == 1 ? "" : "s");
    TextBuffer harness = {0};
    append_renamed_source(&harness, source, length, !has_testing_import);
    text_append(&harness, "\nfunc main() i32 {\n");
    for (int i = 0; i < test_count; i++) {
        text_append(&harness, "    __rz_test_begin(\"");
        text_append(&harness, test_names[i]);
        text_append(&harness, "\")\n    ");
        text_append(&harness, test_names[i]);
        text_append(&harness, "()\n    __rz_test_end()\n");
    }
    text_append(&harness, "    return __rz_test_summary()\n}\n");

    diagnostic_count = 0;
    CompiledProgram compiled = compile_source(options->source_path, harness.data, harness.length, target, cpu,
                                              false, NULL, NULL, -1, options->optimize, options->zen3, false, true, false, false, false);
    free(harness.data);
    if (compiled.binary == NULL || compiled.binary_length == 0) {
        fprintf(stderr, "rzc: failed to build test harness for %s\n", options->source_path);
        return 1;
    }
    char bin_path[512];
    char tmp_path[540];
    const char *ext = target == TARGET_WINDOWS ? ".exe" : "";
    snprintf(bin_path, sizeof bin_path, "%s.rzc-test-%ld%s", options->source_path, process_id(), ext);
    snprintf(tmp_path, sizeof tmp_path, "%s.tmp", bin_path);
    if (!publish_binary(bin_path, tmp_path, compiled.binary, compiled.binary_length, true)) {
        fprintf(stderr, "rzc: cannot write test runner %s\n", bin_path);
        return 1;
    }
    const char *args[] = {bin_path, NULL};
    int exit_code = run_process(args, NULL);
    remove(bin_path);
    free((void *)compiled.assembly);
    free((void *)compiled.definitions);
    free((void *)compiled.header);
    free(compiled.inputs.data);
    free(compiled.assembly_inputs.items);
    return exit_code;
}
