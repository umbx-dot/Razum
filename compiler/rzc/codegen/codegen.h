#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common/text_buffer.h"
#include "linking/linking.h"
#include "syntax/syntax.h"

enum { OPERAND_SIZE = 96 };

typedef struct {
    char text[OPERAND_SIZE];
    bool is_address;
} Operand;

typedef struct {
    const char *bytes;
    size_t length;
} StringConstant;

typedef struct {
    const char *path;
    const char *text;
    size_t length;
} AssemblyInclude;

typedef enum {
    ASSEMBLY_SECTION_DEFAULT,
    ASSEMBLY_SECTION_TEXT,
    ASSEMBLY_SECTION_DATA,
    ASSEMBLY_SECTION_BSS,
    ASSEMBLY_SECTION_READONLY
} AssemblySection;

typedef struct {
    const char *name;
    size_t name_length;
    unsigned alignment;
    unsigned flags;
    bool explicit_alignment;
} AssemblyObjectSection;

typedef struct {
    const char *text;
    PointerList starts;
} LineIndex;

typedef struct {
    PointerList line_indexes;
    int label_count;
    PointerList strings;
    PointerList numbers;
    int relocation_count;
    bool optimize;
    bool zen3;
    bool elf_object;
    bool requires_legacy_inline_assembly;
    bool has_assembly_preprocessor;
    bool has_named_assembly_macros;
} ProgramContext;

typedef struct {
    const char *continue_label;
    const char *break_label;
} LoopLabels;

typedef struct {
    const Symbol *left;
    const Symbol *right;
    const char *reg;
    int last_statement;
    bool ready;
} LoopProduct;

typedef struct {
    LoopProduct entries[2];
    int count;
    int statement;
    bool testing;
} LoopProducts;

typedef struct IndexRange IndexRange;
struct IndexRange {
    const Symbol *index;
    const Symbol *array;
    int limit;
    const IndexRange *outer;
};

typedef struct {
    ProgramContext *program;
    Function *function;
    TextBuffer body;
    int temps_in_use;
    int temp_count;
    int stack_argument_count;
    int last_comment_line;
    PointerList loops;
    const char *saved_registers[7];
    int saved_count;
    const char *saved_vectors[10];
    int saved_vector_count;
    int loop_vector_base;
    LoopProducts *loop_products;
    const IndexRange *index_range;
    bool has_bounds_trap;
    const char *tail_label;
    const char *tail_sum;
} FunctionContext;

bool assembly_links(const PointerList *units, const char *label);
char *emit_assembly_listing(const Program *program, ProgramContext *context, const TextBuffer *functions,
                            const LinkResult *link, bool takes_arguments, const TextBuffer *data,
                            const char *dll_name, bool has_dll_main, bool object, bool emit_bodies);
char *emit_program(const Program *program, const PointerList *units, const char *dll_name, const char *shared_name,
                   bool has_dll_main, bool object, bool keep_assembly, TextBuffer *binary, PointerList *assembly_inputs);
char *emit_def_file(const Program *program, const char *dll_name);
char *emit_c_header(const Program *program, bool dll, TargetCPU cpu);
void emit_coff_header(TextBuffer *output, const Program *program);
void emit_elf_object_wrappers(TextBuffer *output, const Program *program, bool directives);
void emit_elf_object_header(TextBuffer *output, const Program *program);
const char *function_label_prefix(const ProgramContext *program);
const char *relocation_label(ProgramContext *program);
void emit_relocations(TextBuffer *output, const ProgramContext *program, bool is_dll);
int collect_exports(const Program *program, const char **exports);
void emit_export_section(TextBuffer *output, const Program *program, const char *dll_name);
void emit_dll_entry_point(TextBuffer *output, bool flushes_output, bool has_dll_main);
const char *source_line(ProgramContext *program, const char *text, int line, size_t *length);

int string_constant_index(ProgramContext *program, const char *bytes, size_t length);
int number_constant_index(ProgramContext *program, double value);
uint64_t double_bits(double value);
void append_nasm_string(TextBuffer *buffer, const char *bytes, size_t length);

void emit(FunctionContext *context, const char *format, ...);
void emit_label(FunctionContext *context, const char *label);
void emit_source_comment(FunctionContext *context, int line);
const char *new_label(FunctionContext *context, const char *kind);
Operand acquire_temp(FunctionContext *context);
void release_temp(FunctionContext *context);

Operand memory_operand(const Symbol *symbol);
Operand sized_operand(const Symbol *symbol, const char *size);
bool int_operand(const Expression *expression, Operand *operand);
bool double_operand(ProgramContext *program, const Expression *expression, Operand *operand);
bool is_immediate(const Operand *operand);
bool is_memory_symbol(const Symbol *symbol);
void emit_new(FunctionContext *context, Expression *expression);
void emit_zero_stack_buf(FunctionContext *context, const char *label, int size);
const AsmUnit *single_thread_linux_allocator(void);
void emit_release_owner(FunctionContext *context, const Symbol *symbol);
void emit_record_owners(FunctionContext *context, const Symbol *symbol, const StructType *structure, int base, bool clear);
void emit_owner_drops(FunctionContext *context, const OwnerDrop *drop);
void emit_owner_return(FunctionContext *context, const Statement *statement);

void emit_int(FunctionContext *context, Expression *expression);
bool emit_wide_offset(FunctionContext *context, Expression *expression, const char *destination);
bool emit_wide_tree(FunctionContext *context, Expression *expression, const char *destination);
const char *integer_arithmetic_instruction(Operator operator);
void emit_place_load(FunctionContext *context, Expression *expression);
const char *shift_instruction(Operator operator, ValueType type);
bool is_shift(Operator operator);
void emit_conditional(FunctionContext *context, Expression *expression, bool is_floating_result);
bool emit_conditional_move(FunctionContext *context, const Expression *expression);
Operand emit_int_pair(FunctionContext *context, Expression *left, Expression *right);
void emit_double(FunctionContext *context, Expression *expression);
bool emit_double_tree(FunctionContext *context, Expression *expression, const char *target);
bool emit_double_tree_to_symbol(FunctionContext *context, Expression *expression, const Symbol *target);
bool double_tree_fits(const FunctionContext *context, const Expression *expression);
bool double_product_operands(const Expression *expression, const Symbol **left, const Symbol **right);
const char *cached_double_product(FunctionContext *context, const Expression *expression);
const char *double_arithmetic_instruction(Operator operator);
Operand emit_double_pair(FunctionContext *context, Expression *left, Expression *right);
void emit_value(FunctionContext *context, Expression *expression, ValueType target);
void emit_narrow(FunctionContext *context, ValueType type);
void emit_int_to_double(FunctionContext *context, ValueType source);
void emit_double_to_int(FunctionContext *context, ValueType target);
void emit_divide(FunctionContext *context, ValueType operation);
bool emit_const_divide(FunctionContext *context, Expression *expression);
void emit_load_floating(FunctionContext *context, const Symbol *symbol, const char *target);
void emit_store_floating(FunctionContext *context, const Symbol *symbol);
bool place_text(const Expression *expression, char *text, size_t size);
bool place_text_in(const FunctionContext *context, const Expression *expression, char *text, size_t size);
void emit_address(FunctionContext *context, Expression *expression);
void emit_array_bounds(FunctionContext *context, const Expression *access);
void emit_array_value(FunctionContext *context, Expression *value);
void emit_slice_literal(FunctionContext *context, Expression *value);
void emit_slice_literal_at(FunctionContext *context, Expression *value, const char *stack_label);
void emit_append_call(FunctionContext *context, Expression *value);
void emit_array_binding(FunctionContext *context, const Symbol *symbol, Expression *value, bool replaces_owner);
void emit_array_parameter_bounds(FunctionContext *context, TextBuffer *output);
bool plan_index_range(IndexRange *range, const Statement *loop, const IndexRange *outer);
bool index_range_covers(const IndexRange *range, const Expression *access);
void emit_length(FunctionContext *context, const Expression *expression);
const char *size_word(ValueType type);
const char *sized_register(ValueType type, bool is_rcx);
void emit_load_from(FunctionContext *context, ValueType type, const char *place);
void emit_store_to(FunctionContext *context, ValueType type, const char *place, bool from_rcx);
void emit_place_store(FunctionContext *context, Expression *target, Expression *value);
void emit_place_compound(FunctionContext *context, Expression *target, Operator operator, Expression *value);
void emit_place_increment(FunctionContext *context, Expression *target, bool is_increment);
void emit_copy(FunctionContext *context, Expression *target, Expression *source);
void emit_aggregate_declaration(FunctionContext *context, Statement *statement);
void jump_if(FunctionContext *context, Expression *expression, const char *target, bool when_true);
void emit_condition_value(FunctionContext *context, Expression *expression);
void emit_call(FunctionContext *context, Expression *call);
void emit_call_with_record_slot(FunctionContext *context, Expression *call, const Operand *record_slot);
void emit_record_binding(FunctionContext *context, const Symbol *target, Expression *call, bool replaces_owner);
void emit_record_return(FunctionContext *context, const Statement *statement);
void emit_copy_bytes(FunctionContext *context, int size);
void emit_map_lookup(FunctionContext *context, Expression *call);
void emit_shrink_array(FunctionContext *context, Expression *call);

void emit_statement(FunctionContext *context, Statement *statement);
void emit_simple_statement(FunctionContext *context, Statement *statement);
void emit_assignment(FunctionContext *context, Statement *statement);
void emit_control(FunctionContext *context, Statement *statement);
void emit_vector_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_double_array_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_small_double_array_loop(FunctionContext *context, const Statement *statement);
bool emit_byte_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_byte_fill_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_strided_store_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_packed_double_loop_prefix(FunctionContext *context, const Statement *statement);
bool emit_pairwise_double_loop(FunctionContext *context, const Statement *statement);
typedef struct {
    Symbol *symbol;
    int start;
    int end;
    uint64_t weight;
    bool is_float;
    bool pinned;
} LiveInterval;

int loop_invariant_prefix_count(const Statement *body, const Statement *step);
int compute_live_intervals(const Function *function, LiveInterval *out, int cap);
void plan_loop_products(FunctionContext *context, Expression *condition, const Statement *body, LoopProducts *products);
void emit_cached_loop_test(FunctionContext *context, Expression *condition, const char *top, const char *end, LoopProducts *products);
const char *reserve_loop_vector(FunctionContext *context, int index);
bool emit_mask_select(FunctionContext *context, Statement *statement);
bool mask_test_operands(const Expression *expression, const char **value, Operand *mask);
void emit_epilogue(FunctionContext *context);
void setup_tail_recursion(FunctionContext *context);
bool emit_tail_return(FunctionContext *context, Expression *expression);
void emit_fast_return(FunctionContext *context, TextBuffer *output);
bool small_recurrence(const Function *function, const Statement *guard, uint64_t *table, int size, int *first);
void assign_registers(FunctionContext *context);
typedef enum {
    ASSEMBLY_INPUT_RAW,
    ASSEMBLY_INPUT_MACROS,
    ASSEMBLY_INPUT_EXPANDED
} AssemblyInput;

bool native_user_assembly_syntax(const char *text, bool external, AssemblyInput input);
static inline char assembly_ascii_lower(char value) {
    return value >= 'A' && value <= 'Z' ? (char)(value + ('a' - 'A')) : value;
}

static inline bool assembly_word_matches(const char *text, const char *lowercase, size_t length) {
    for (size_t index = 0; index < length; index++) {
        if (assembly_ascii_lower(text[index]) != lowercase[index]) {
            return false;
        }
    }
    return true;
}

static inline void assembly_lower_word(char *text) {
    for (; *text != '\0' && *text != ' ' && *text != '\t'; text++) {
        if (*text >= 'A' && *text <= 'Z') {
            *text = assembly_ascii_lower(*text);
        }
    }
}

const char *assembly_quote_end(const char *start, const char *end);
const char *assembly_data_bytes(TextBuffer *data, const char *text);
char *assembly_operand_comma(char *line);
size_t assembly_visible_length(const char *line, size_t length);
#define ASSEMBLY_BINARY_MARKER "__rzc_binary "

typedef struct {
    const char *path;
    size_t path_length;
    const char *offset;
    size_t offset_length;
    const char *count;
    size_t count_length;
} AssemblyBinary;

const AssemblyInclude *load_assembly_input(PointerList *inputs, const char *literal, size_t length, size_t available);
const char *assembly_binary_arguments(const char *line, size_t length);
const char *assembly_binary_line_arguments(const char *line, size_t length, size_t *label_length);
bool assembly_mentions_binary(const char *source);
size_t assembly_label_width(const char *line, size_t length);
bool parse_assembly_binary(const char *arguments, const char *end, AssemblyBinary *binary);
AssemblySection assembly_section(const char *line, size_t length, unsigned *alignment);
bool assembly_elf_section(const char *line, size_t length, AssemblyObjectSection *section);
bool assembly_coff_section(const char *line, size_t length, AssemblyObjectSection *section);
const char *assembly_include_arguments(const char *line, size_t length);
typedef struct {
    PointerList *inputs;
    PointerList defines;
    PointerList aliases;
    PointerList contexts;
    size_t macro_expansions;
    bool aliases_disabled;
    bool legacy;
} AssemblyResolution;

bool preprocess_assembly(const TextBuffer *source, TextBuffer *result, AssemblyResolution *resolution);
bool generated_integer(const char *text, uint64_t *value);
bool assembly_integer_expression(const char *text, uint64_t *value);
const char *assembly_integer_prefix(const char *text, uint64_t *value);
const AsmUnit *resolve_assembly_unit(const AsmUnit *unit, void *context);
void emit_asm_block(FunctionContext *context, const char *text);
Operand string_address(FunctionContext *context, const char *bytes, size_t length);
void emit_function(ProgramContext *program, Function *function, TextBuffer *output);
void peephole_x64_assembly(TextBuffer *input);

void emit_pe_header(TextBuffer *output, bool is_dll, bool is_window_program, bool separate_endpoints);
void emit_entry_point(TextBuffer *output, bool flushes_output, bool takes_arguments);
void emit_linux_entry_point(TextBuffer *output, bool flushes_output, bool takes_arguments, bool keeps_environment);
void emit_elf_header(TextBuffer *output, bool separate_endpoints);
void emit_elf_https_backend(TextBuffer *output);
void emit_archive_backend(TextBuffer *output, Target target);
void emit_data_section(TextBuffer *output, ProgramContext *program, const Program *source_program);
void emit_aggregate_global(TextBuffer *output, ProgramContext *program, const GlobalVariable *variable);
void emit_import_section(TextBuffer *output, const PointerList *imports);
