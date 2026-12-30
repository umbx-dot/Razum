#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "common/text_buffer.h"
#include "common/input_list_hash.h"
#include "syntax/syntax.h"

typedef struct {
    const char *source_path;
    const char *output_path;
    Target target;
    TargetCPU cpu;
    bool asm_only;
    bool keep_asm;
    bool check_only;
    bool read_stdin;
    bool run;
    bool dll;
    bool object;
    bool shared;
    bool symbols;
    bool migrate_v4;
    bool format_only;
    bool format_write;
    bool verify_only;
    bool verify_build;
    bool verify_json;
    bool test_only;
    bool test_build;
    bool help;
    const char *show_source;
    int window_program;
    bool optimize;
    bool zen3;
} Options;

typedef struct {
    const char *assembly;
    const char *definitions;
    const char *header;
    const char *binary;
    size_t binary_length;
    TextBuffer inputs;
    PointerList assembly_inputs;
} CompiledProgram;

typedef struct {
    Program *program;
    PointerList units;
    bool is_module;
} LoadedProgram;

bool parse_options(int argc, char **argv, Options *options);
bool parse_target_name(const char *target, Target *out_target, TargetCPU *out_cpu);
void print_supported_targets(void);
char *replace_extension(const char *path, const char *extension);
char *read_source(const Options *options, size_t *length);
typedef struct {
    const char *name;
    const char *bits;
    const char *flip;
    const char *sum;
    bool is_integer;
} TemplateType;

extern const TemplateType TEMPLATE_TYPES[];
extern const int TEMPLATE_TYPE_COUNT;
char *instantiate_template(const char *text, const TemplateType *type, TextBuffer *output);

typedef struct {
    const char *text;
    size_t len;
    uint32_t hash;
} IdentEntry;

typedef struct {
    IdentEntry *buckets;
    int capacity;
    int count;
} IdentSet;

extern PointerList import_folders;
extern bool load_all_embedded;

bool ident_set_has(const IdentSet *set, const char *s, size_t len);
void ident_set_scan(IdentSet *set, const char *text, size_t length);
bool embedded_symbols_match(const IdentSet *set, const char *symbols);

LoadedProgram load_program(const char *main_path, const char *main_text, size_t main_length, Target target, TargetCPU cpu,
                           bool allow_module, TextBuffer *inputs);
const Program *load_linux_runtime(const Program *program);
CompiledProgram compile_source(const char *source_path, const char *text, size_t length, Target target, TargetCPU cpu, bool check_only,
                               const char *dll_name, const char *shared_name, int window_program, bool optimize,
                               bool zen3, bool object, bool use_encoder, bool keep_assembly, bool trace_inputs, bool verify_before_build);
void record_input(TextBuffer **inputs, char kind, const char *path, const char *text, size_t size);
void record_input_list(TextBuffer **inputs, char kind, const char *path, PathKind status, const PointerList *paths, int first);
void print_symbols(const Program *program);
bool print_embedded_source(const char *path);
int print_doc_command(int argc, char **argv);
LoadedProgram analyze_source(const char *source_path, const char *text, size_t length, Target target, TargetCPU cpu);
int run_source_tests(const Options *options, const char *source, size_t length);

int compile_command(int argc, char **argv, const char *receipt_path);
int compile_project_batch(const char *path);
