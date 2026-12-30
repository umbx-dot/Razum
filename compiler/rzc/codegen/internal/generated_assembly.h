#pragma once

#include "codegen/codegen.h"
#include "codegen/codegen.h"
#include "codegen/internal/internal.h"
#include "linking/linking.h"

#ifdef RAZUM_INTERNAL_ENCODER
typedef struct {
    const char *name;
    int scope;
    int value;
    int object_section;
    bool defined;
    uint64_t hash;
} GeneratedSymbol;

typedef struct {
    const char *name;
    size_t length;
    int referenced_index;
} GeneratedExternal;

typedef struct {
    AssemblyObjectSection attributes;
    TextBuffer instructions;
    int index;
    int first_instruction;
} GeneratedObjectSection;

typedef struct {
    GeneratedObjectSection *section;
    size_t offset;
} GeneratedSectionSpan;

typedef struct {
    InternalProgram program;
    PointerList labels;
    GeneratedSymbol **label_slots;
    size_t label_capacity;
    PointerList constants;
    PointerList runtime_constants;
    PointerList declared_externals;
    PointerList referenced_externals;
    PointerList object_sections;
    PointerList section_spans;
    const PointerList *imports;
    const PointerList *inputs;
    int scope;
    unsigned section_alignment[ASSEMBLY_SECTION_READONLY + 1];
    GeneratedObjectSection *current_object_section;
    bool relocatable_object;
} GeneratedAssembly;

typedef enum {
    GENERATED_INVALID, GENERATED_REGISTER, GENERATED_MEMORY, GENERATED_IMMEDIATE, GENERATED_VECTOR, GENERATED_FLOAT_STACK
} GeneratedOperandKind;

typedef struct {
    GeneratedOperandKind kind;
    int reg;
    int width;
    int index;
    int scale;
    int32_t displacement;
    int symbol;
    bool absolute;
    uint8_t displacement_width;
    bool address32;
    uint64_t immediate;
} GeneratedOperand;

enum {
    ADDRESS_RELATIVE = 1, ADDRESS_ABSOLUTE = 2, ADDRESS_NO_SPLIT = 4,
    ADDRESS_DISPLACEMENT_BYTE = 8, ADDRESS_DISPLACEMENT_DWORD = 16
};

enum { GENERATED_REGISTER_CODE = 15, GENERATED_BYTE_HIGH = 16, GENERATED_BYTE_REX = 32 };
enum { ENCODER_LEGACY_WORD_PREFIX = 4, ENCODER_SCALAR_ADDRESS32 = 8, ENCODER_SCALAR_REX_INDEX_BASE = 17 };

TextBuffer encode_generated_functions(const TextBuffer *functions, const TextBuffer *data, Target target,
                                      bool window_program, bool arguments, bool void_main, bool flush, bool environment,
                                      const LinkResult *link, const PointerList *inputs);
TextBuffer encode_generated_dylib(const Program *program, const TextBuffer *wrappers, const TextBuffer *functions,
                                  const TextBuffer *data, const LinkResult *link, const char *dylib_name,
                                  const PointerList *inputs);
void darwin_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label, int exit_index,
                           bool arguments, bool void_main, bool environment);
TextBuffer darwin_x64_convert_pe(const GeneratedAssembly *assembly, Target target, const TextBuffer *pe);
void bsd_x64_emit_entry(GeneratedAssembly *assembly, int main_label, int flush_label, int exit_index,
                        bool arguments, bool void_main, bool environment);
TextBuffer bsd_x64_convert_pe(const GeneratedAssembly *assembly, Target target, const TextBuffer *pe);
TextBuffer encode_bsd_x64_shared(const Program *program, const TextBuffer *wrappers, const TextBuffer *functions,
                                 const TextBuffer *data, const LinkResult *link, const char *shared_name,
                                 const PointerList *inputs);
TextBuffer encode_generated_object(const Program *program, const TextBuffer *wrappers, const TextBuffer *functions,
                                   const TextBuffer *data, const LinkResult *link, const char *shared_name, const PointerList *inputs);
TextBuffer encode_generated_dll(const Program *program, const TextBuffer *entry, const TextBuffer *functions,
                                const TextBuffer *data, const LinkResult *link, const char *dll_name, const PointerList *inputs);
TextBuffer internal_object_image(GeneratedAssembly *assembly, const Program *program, const char *shared_name);
bool generated_runtime_supported(const LinkResult *link, bool linux_target, bool embedded_payloads);
extern const char generated_https_origin[];
extern const char generated_archive_origin[];
bool generated_foreign_imports(GeneratedAssembly *assembly);
bool generated_runtime(GeneratedAssembly *assembly, const PointerList *units, TextBuffer *code, TextBuffer *data, TextBuffer *bss, TextBuffer *readonly);
bool generated_readonly(GeneratedAssembly *assembly, const TextBuffer *readonly);
bool generated_bss(GeneratedAssembly *assembly, const TextBuffer *bss);
GeneratedSymbol *generated_label(GeneratedAssembly *assembly, const char *name);
bool generated_register(const char *text, GeneratedOperand *operand);
bool generated_byte_registers_compatible(GeneratedOperand left, GeneratedOperand right);
GeneratedOperand generated_operand(GeneratedAssembly *assembly, char *text);
GeneratedOperand generated_x87_operand(GeneratedAssembly *assembly, char *text);
int generated_address_prefix(char **text);
char *generated_trim(char *text);
bool generated_fixed_opcode(InternalProgram *program, const char *name);
bool generated_string_instruction(InternalProgram *program, const char *name, uint32_t repeat);
bool generated_atomic(GeneratedAssembly *assembly, const char *name, char *arguments, bool locked);
bool generated_bit_test(GeneratedAssembly *assembly, const char *name, char *arguments, bool locked);
bool generated_counter_branch(GeneratedAssembly *assembly, const char *name, char *arguments);
bool generated_stack(GeneratedAssembly *assembly, char *arguments, bool push);
bool generated_instruction(GeneratedAssembly *assembly, char *line);
bool parse_generated_lines(GeneratedAssembly *assembly, const char *source, size_t remaining);
bool declare_generated_externals(GeneratedAssembly *assembly, char *arguments);
bool generated_external_branch(GeneratedAssembly *assembly, const char *arguments, int opcode);
GeneratedObjectSection *register_generated_object_section(GeneratedAssembly *assembly, AssemblyObjectSection attributes);
void mark_generated_section_span(GeneratedAssembly *assembly, GeneratedObjectSection *section, size_t offset);
bool generated_repeated_instruction(GeneratedAssembly *assembly, char *line);
bool generated_scalar(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right);
bool generated_arithmetic_opcode(const char *name, int *opcode, int *group);
bool generated_word(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right);
bool generated_byte(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right);
bool generated_bswap(InternalProgram *program, GeneratedOperand operand);
bool generated_movbe(InternalProgram *program, GeneratedOperand left, GeneratedOperand right);
bool generated_crc32(InternalProgram *program, GeneratedOperand destination, GeneratedOperand source);
bool generated_x87(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right);
bool generated_x87_memory(InternalProgram *program, const char *name, GeneratedOperand operand);
bool generated_x87_stack(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right);
bool generated_imul(InternalProgram *program, GeneratedOperand dest, GeneratedOperand source, GeneratedOperand literal);
bool generated_bmi2(InternalProgram *program, const char *name, GeneratedOperand destination,
                    GeneratedOperand middle, GeneratedOperand last);
bool generated_sse(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right, GeneratedOperand last);
bool generated_avx(InternalProgram *program, const char *name, GeneratedOperand dest, GeneratedOperand left, GeneratedOperand right,
                   GeneratedOperand immediate);
char *generated_literal_directive(char *line, unsigned *width, uint64_t *count);
unsigned generated_zero_alignment(char *line);
bool generated_code_literals(InternalProgram *program, char *line);
bool generated_binary_marker(const char *line);
bool generated_binary_bytes(const GeneratedAssembly *assembly, const char *line, const char **bytes, size_t *length);
bool generated_code_binary(GeneratedAssembly *assembly, const char *line);
bool generated_data(GeneratedAssembly *assembly, const char *source, size_t length);
bool generated_blob(GeneratedAssembly *assembly, const char *label, const unsigned char *bytes, size_t length);
bool generated_literal_values(TextBuffer *data, char *line, unsigned width, size_t limit);
void generated_modrm(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int immediate_width, uint32_t literal);
void generated_modrm_sse_map(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int map, int immediate);
void generated_modrm_locked(InternalProgram *program, int opcode, int field, GeneratedOperand operand,
                            int immediate_width, uint32_t literal);
void generated_modrm_avx(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int vector_source,
                         int map, bool ymm, int immediate);
#endif
