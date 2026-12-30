#pragma once

#include "common/text_buffer.h"
#include "syntax/syntax.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "internal_encoder.h"

typedef enum {
    ENCODER_LABEL, ENCODER_MOV_IMM, ENCODER_MOV_REG32, ENCODER_ZERO_REG32, ENCODER_CALL, ENCODER_JUMP,
    ENCODER_RET, ENCODER_SYSCALL, ENCODER_DATA_ADDRESS, ENCODER_TEST_REG64, ENCODER_ADD_REG64,
    ENCODER_SUB_REG64, ENCODER_CMP_IMM8, ENCODER_JUMP_IF, ENCODER_SUB_RSP, ENCODER_CALL_RIP,
    ENCODER_ADD_RSP, ENCODER_MOV_REG64, ENCODER_PUSH, ENCODER_POP, ENCODER_STORE_STACK64,
    ENCODER_LOAD_STACK32, ENCODER_ADDRESS_STACK, ENCODER_LOAD_RIP, ENCODER_CALL_REG,
    ENCODER_MUL_REG64, ENCODER_CMP_REG64, ENCODER_TEST_REG32, ENCODER_STORE_STACK32,
    ENCODER_ADD_REG32, ENCODER_SUB_REG32, ENCODER_MUL_REG32, ENCODER_CMP_REG32,
    ENCODER_SCALAR, ENCODER_MOV_LITERAL, ENCODER_CDQ, ENCODER_CQO, ENCODER_BMI_SHIFT,
    ENCODER_DATA_LABEL, ENCODER_DATA_POINTER, ENCODER_AVX_SCALAR, ENCODER_TRAP, ENCODER_PAUSE, ENCODER_REP_STOSB, ENCODER_CALL_IMPORT, ENCODER_RDTSC, ENCODER_CLC, ENCODER_STC, ENCODER_CODE_LITERAL, ENCODER_CODE_ALIGN, ENCODER_VZEROUPPER, ENCODER_REP_MOVSB, ENCODER_LOCKED_SCALAR, ENCODER_REP_STOSD, ENCODER_REP_MOVSD, ENCODER_CPUID, ENCODER_SSE_MAPPED, ENCODER_LOAD_IMPORT, ENCODER_NOP,
    ENCODER_BSS_SIZE, ENCODER_BSS_LABEL, ENCODER_READONLY_START, ENCODER_READONLY_LABEL, ENCODER_DATA_ALIGNMENT, ENCODER_READONLY_ALIGN,
    ENCODER_COUNTER_BRANCH, ENCODER_EXTERNAL_BRANCH, ENCODER_OBJECT_SECTION_START, ENCODER_OBJECT_SECTION_BRANCH,
    ENCODER_LINUX_EXIT, ENCODER_ARM64_SET_CONDITION, ENCODER_ARM64_EXTEND,
    ENCODER_ARM64_LOAD_STACK, ENCODER_ARM64_STORE_STACK, ENCODER_ARM64_INTEGER_BINARY, ENCODER_ARM64_NEGATE,
    ENCODER_ARM64_NOT, ENCODER_ARM64_PRINT_DECIMAL, ENCODER_ARM64_DIVIDE_FAULT, ENCODER_ARM64_LOAD_MEMORY,
    ENCODER_ARM64_STORE_MEMORY, ENCODER_ARM64_SCALED_ADD, ENCODER_ARM64_CLEAR_BLOCKS, ENCODER_ARM64_BOUNDS_FAULT,
    ENCODER_ARM64_ALLOCATE_ARRAY, ENCODER_ARM64_RELEASE_ARRAY, ENCODER_ARM64_COPY_BLOCKS, ENCODER_ARM64_GLOBAL_ADDRESS,
    ENCODER_ARM64_TEXT_LENGTH, ENCODER_ARM64_FIND_BYTE, ENCODER_ARM64_READ_INPUT_BYTE, ENCODER_ARM64_READ_INPUT_LINE,
    ENCODER_ARM64_READ_INTEGER, ENCODER_ARM64_FLOAT_UNARY, ENCODER_ARM64_FLOAT_BINARY, ENCODER_ARM64_CODE_ADDRESS,
    ENCODER_ARM64_SYSCALL, ENCODER_ARM64_SAVE_ENTRY_STACK, ENCODER_ARM64_GET_ENVIRONMENT, ENCODER_ARM64_COPY_BYTES,
    ENCODER_ARM64_THREAD_PRIMITIVE, ENCODER_ARM64_JSON_ASCII_END, ENCODER_ARM64_AES_CPU_FEATURES,
    ENCODER_ARM64_AES_ENCRYPT_HARDWARE, ENCODER_ARM64_GCM_MULTIPLY_HARDWARE,
    ENCODER_ARM64_FILL_PIXELS, ENCODER_ARM64_COPY_PIXELS, ENCODER_ARM64_ASM_WORD, ENCODER_ARM64_LITERAL_ADDRESS, ENCODER_ARM64_EXTERNAL_BRANCH,
    ENCODER_RISCV64_INT_BINARY, ENCODER_RISCV64_EXTEND_UNSIGNED, ENCODER_RISCV64_LOAD_STACK64,
    ENCODER_RISCV64_LOAD_MEMORY, ENCODER_RISCV64_STORE_MEMORY, ENCODER_RISCV64_SCALE_INDEX, ENCODER_RISCV64_FP,
    ENCODER_RISCV64_ADD_IMM, ENCODER_RISCV64_UNSIGNED_DIVMOD, ENCODER_RISCV64_NARROW,
    ENCODER_RISCV64_GLOBAL_ADDRESS, ENCODER_RISCV64_CODE_ADDRESS, ENCODER_RISCV64_THREAD_PRIMITIVE,
    ENCODER_RISCV64_ASM_WORD, ENCODER_RISCV64_EXTERNAL_BRANCH, ENCODER_LINUX_WRITE_LITERAL,
    ENCODER_LINUX_INDEX_LOAD, ENCODER_LINUX_INDEX_STORE, ENCODER_LINUX_LOAD, ENCODER_LINUX_STORE, ENCODER_LINUX_NARROW,
    ENCODER_LINUX_BINARY, ENCODER_LINUX32_THUNK, ENCODER_ARM32_VFP
} EncoderOperation;

enum {
    ENCODER_RAX = 0, ENCODER_RCX = 1, ENCODER_RDX = 2, ENCODER_RBX = 3, ENCODER_RSP = 4, ENCODER_RSI = 6, ENCODER_RDI = 7,
    ENCODER_R8 = 8, ENCODER_R9 = 9, ENCODER_R12 = 12, ENCODER_R13 = 13,
    ENCODER_LINK_REGISTER = 30, ENCODER_ARM64_FIRST_ARGUMENT = 32, ENCODER_ARM64_ARGUMENTS = 8,
    ENCODER_ARM64_SCRATCH = 40, ENCODER_ARM64_ADDRESS = 41, ENCODER_ARM64_RESULT = 42, ENCODER_ARM64_CALLEE = 43,
    ENCODER_RISCV64_FIRST_ARGUMENT = 32, ENCODER_RISCV64_ARGUMENTS = 8, ENCODER_RISCV64_SYSCALL_NUMBER = 44,
    ENCODER_RISCV64_ZERO = 45, ENCODER_RISCV64_ADDRESS = 46, ENCODER_RISCV64_ENTRY = 47, ENCODER_RISCV64_FRAME_MAX = 0x100000,
    ENCODER_LINUX32_FRAME_MAX = 0x100000,
    ENCODER_RISCV64_RESULT = 42, ENCODER_RISCV64_CALLEE = 43,
    ENCODER_RISCV64_LENGTH = ENCODER_RSI,
    ENCODER_RISCV64_ARGUMENT_SLOTS = 32,
    ENCODER_RISCV64_FLOAT0 = 48, ENCODER_RISCV64_FLOAT1 = 49, ENCODER_RISCV64_FLOAT2 = 50,
    ENCODER_ARM64_FLOAT0 = 48, ENCODER_ARM64_FLOAT1, ENCODER_ARM64_FLOAT2,
    ENCODER_ARM64_ARGUMENT_SLOTS = 32,
    ENCODER_ARM64_FRAME_MAX = 0xfff000,
    ENCODER_BELOW = 2, ENCODER_ABOVE_EQUAL = 3, ENCODER_EQUAL = 4, ENCODER_NOT_EQUAL = 5, ENCODER_BELOW_EQUAL = 6,
    ENCODER_ABOVE = 7, ENCODER_LESS = 12, ENCODER_GREATER_EQUAL = 13,
    ENCODER_LESS_EQUAL = 14, ENCODER_GREATER = 15,
    ENCODER_WRITE_LABEL = 0, ENCODER_WRITE_AGAIN = 1, ENCODER_WRITE_DONE = 2,
    ENCODER_WRITE_FILE = 3, ENCODER_FUNCTION_LABEL = 4,
    ENCODER_PE_EXIT_PROCESS = 0, ENCODER_PE_GET_STD_HANDLE = 1, ENCODER_PE_GET_CONSOLE_MODE = 2,
    ENCODER_PE_WRITE_CONSOLE = 3, ENCODER_PE_WRITE_FILE = 4,
    ENCODER_PE_IMPORT_EXIT = 0, ENCODER_PE_IMPORT_STDIO = 1, ENCODER_PE_IMPORT_ARGUMENTS = 2, ENCODER_PE_IMPORT_LINKED = 3,
    ENCODER_BRANCH_SHORT = 1, ENCODER_BRANCH_NEAR = 2,
    ENCODER_SECTION_ALIGNMENT = 1,
    ENCODER_WINDOWS_LITERAL_LIMIT = 8192
};

enum {
    ARM64_ADD, ARM64_SUBTRACT, ARM64_MULTIPLY, ARM64_AND, ARM64_OR, ARM64_XOR,
    ARM64_SHIFT_LEFT, ARM64_SHIFT_RIGHT, ARM64_DIVIDE, ARM64_REMAINDER,
    ARM64_WIDE = 1, ARM64_SIGNED = 2,
};

typedef enum {
    ARM64_FLOAT_MOVE, ARM64_FLOAT_FROM_BITS, ARM64_FLOAT_NARROW, ARM64_FLOAT_WIDEN,
    ARM64_FLOAT_FROM_SIGNED, ARM64_FLOAT_FROM_UNSIGNED, ARM64_FLOAT_TO_SIGNED, ARM64_FLOAT_NEGATE, ARM64_FLOAT_TO_BITS,
    ARM64_FLOAT_SQRT, ARM64_FLOAT_FLOOR, ARM64_FLOAT_CEIL, ARM64_FLOAT_TRUNCATE, ARM64_FLOAT_UNRECOGNIZED
} Arm64FloatUnary;

typedef enum {
    ARM64_FLOAT_ADD, ARM64_FLOAT_SUBTRACT, ARM64_FLOAT_MULTIPLY, ARM64_FLOAT_DIVIDE, ARM64_FLOAT_COMPARE
} Arm64FloatBinary;

typedef enum {
    RISCV64_INT_DIVIDE, RISCV64_INT_REMAINDER, RISCV64_INT_AND, RISCV64_INT_OR, RISCV64_INT_XOR,
    RISCV64_INT_SHIFT_LEFT, RISCV64_INT_SHIFT_RIGHT, RISCV64_INT_EQUAL, RISCV64_INT_NOT_EQUAL,
    RISCV64_INT_LESS, RISCV64_INT_GREATER, RISCV64_INT_LESS_EQUAL, RISCV64_INT_GREATER_EQUAL
} Riscv64IntBinary;

typedef enum {
    RISCV64_FP_ADD, RISCV64_FP_SUBTRACT, RISCV64_FP_MULTIPLY, RISCV64_FP_DIVIDE,
    RISCV64_FP_EQUAL, RISCV64_FP_LESS, RISCV64_FP_LESS_EQUAL, RISCV64_FP_MOVE, RISCV64_FP_NEGATE,
    RISCV64_FP_BITS_TO_SINGLE, RISCV64_FP_BITS_TO_DOUBLE,
    RISCV64_FP_WIDEN, RISCV64_FP_NARROW, RISCV64_FP_FROM_SIGNED, RISCV64_FP_FROM_ULONG, RISCV64_FP_FROM_UINT,
    RISCV64_FP_TO_SIGNED, RISCV64_FP_TO_UNSIGNED, RISCV64_FP_DOUBLE_TO_BITS,
    RISCV64_FP_SQRT, RISCV64_FP_TO_FLOOR, RISCV64_FP_TO_CEIL, RISCV64_FP_COPY_SIGN
} Riscv64FloatOp;

typedef enum {
    LINUX32_AND, LINUX32_OR, LINUX32_XOR, LINUX32_SHL, LINUX32_SHR, LINUX32_SAR
} Linux32Binary;

typedef struct {
    const Function *function;
    int label;
} InternalFunction;

typedef struct {
    const Symbol *symbol;
    uint32_t offset;
    bool zero_fill;
} InternalGlobal;

typedef struct {
    size_t length;
    uint32_t offset;
} InternalString;

typedef struct {
    const char *symbol;
    int label;
} DarwinArm64Import;

typedef struct {
    PointerList functions;
    PointerList globals;
    PointerList strings;
    PointerList arm64_asm_labels;
    PointerList arm64_asm_references;
    PointerList darwin_imports;
    int label_count;
    const Function *function;
    int frame;
    int spills;
    int arm64_temporary;
    int riscv64_temporary;
    int loop_end;
    int loop_continue;
    const struct IndexRange *index_range;
    TextBuffer instructions;
    size_t extra_code_padding;
    TextBuffer data;
    TextBuffer writable;
    TextBuffer arm64_pointer_fixups;
    size_t arm64_zero_fill;
    TextBuffer imports;
    TextBuffer import_libraries;
    TextBuffer import_symbols;
    bool writes;
    bool arm64_sync_output;
    int arm64_output_labels[2];
    int decimal_label;
    int riscv64_text_length_label;
    int divide_fault_label;
    int bounds_fault_label;
#ifdef RAZUM_LINUX32_ENCODER
    bool linux32_entry_sp;
    int linux32_temporary;
    int linux32_udiv_label;
    int linux32_sdiv_label;
    int linux32_strlen_label;
    int linux32_add64_label;
    int linux32_sub64_label;
    int linux32_mul64_label;
    int linux32_udiv64_label;
    int linux32_sdiv64_label;
    int linux32_shl64_label;
    int linux32_shr64_label;
    int linux32_sar64_label;
    int linux32_decimal64_label;
#endif
    int allocate_array_label;
    int release_array_label;
    int find_byte_label;
    int read_input_byte_label;
    int read_input_line_label;
    int read_integer_label;
    const Program *runtime_libraries;
    const Program *source_program;
    bool optimize;
    bool windows;
    bool android;
    bool darwin;
    bool uefi;
    TargetCPU cpu;
    bool window_program;
    bool arguments;
    bool arm64_relocatable;
    bool separate_data;
    bool readonly;
} InternalProgram;

static inline uint64_t internal_import_reserve(const InternalProgram *program, size_t library_count, size_t import_count) {
    return 1024 + program->imports.length + 36 * (uint64_t)library_count + 19 * (uint64_t)import_count;
}


static inline bool internal_riscv64_wide(ValueType type) {
    return type == TYPE_LONG || type == TYPE_ULONG;
}

static inline bool internal_riscv64_register64(ValueType type) {
    return internal_riscv64_wide(type) || type == TYPE_DOUBLE || type == TYPE_STRING || type == TYPE_POINTER ||
           type == TYPE_FUNCTION;
}

static inline bool internal_riscv64_scalar(ValueType type) {
    return is_integer(type) || type == TYPE_BOOL || type == TYPE_STRING || type == TYPE_POINTER || type == TYPE_FUNCTION;
}

void internal_instruction(InternalProgram *program, EncoderOperation operation, int first, uint32_t second);
void internal_instruction_extra(InternalProgram *program, EncoderOperation operation, int first, uint32_t second, uint32_t extra);
void internal_console_entry(InternalProgram *program, int main_label, int argument_label, int flush_label);
TextBuffer internal_image(InternalProgram *program, const char **listing, int first_label);
int internal_label(InternalProgram *program);
const char *internal_arm64_listing(const InternalProgram *program, const uint8_t *image, const int32_t *positions,
                                   int first_label, int last_label);
const char *internal_riscv64_listing(const InternalProgram *program, const uint8_t *image, const int32_t *positions,
                                     int first_label, int last_label, bool word_positions, int code_offset);
#ifdef RAZUM_LINUX32_ENCODER
const char *internal_linux32_listing(const InternalProgram *program, const uint8_t *image, const int32_t *positions,
                                     int first_label, int last_label, size_t data_offset);
#endif
int internal_local(const InternalProgram *program, const Symbol *symbol);
#ifdef RAZUM_LINUX32_ENCODER
bool internal_linux32_wide(ValueType type);
bool internal_linux32_big_endian(TargetCPU cpu);
int internal_linux32_lo(TargetCPU cpu);
int internal_linux32_hi(TargetCPU cpu);
int internal_linux32_call_saved(TargetCPU cpu);
bool internal_linux32_scalar(ValueType type);
bool internal_linux32_element(const Shape *shape);
int internal_linux32_width(ValueType type);
int internal_linux32_bias(TargetCPU cpu, ValueType type);
void internal_linux32_narrow(InternalProgram *program, ValueType type);
bool internal_linux32_value(InternalProgram *program, const Expression *value, ValueType type);
bool internal_linux32_expression(InternalProgram *program, const Expression *value);
bool internal_linux32_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op);
bool internal_linux32_arithmetic(InternalProgram *program, Operator op, ValueType type);
void internal_linux32_divmod(InternalProgram *program);
const InternalGlobal *internal_linux32_global_slot(InternalProgram *program, const Symbol *symbol);
bool internal_linux32_global(InternalProgram *program, const Symbol *symbol);
bool internal_linux32_print(InternalProgram *program, const Function *target, const Expression *value);
void internal_linux32_io(InternalProgram *program);
void internal_linux32_wide_load(InternalProgram *program);
void internal_linux32_wide_store(InternalProgram *program);
bool internal_linux32_wide_binary(InternalProgram *program, Operator op, ValueType type);
bool internal_linux32_wide_compare(InternalProgram *program, const Expression *value, int label);
void internal_linux32_wide_runtime(InternalProgram *program);
void internal_linux32_wide_divmod(InternalProgram *program);
bool internal_linux32_allocate(InternalProgram *program, const Expression *value, bool array);
bool internal_linux32_array(InternalProgram *program, const Expression *value);
void internal_linux32_save(InternalProgram *program, bool pair);
void internal_linux32_restore(InternalProgram *program, bool pair);
bool internal_linux32_bind(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces);
void internal_linux32_release(InternalProgram *program, int offset);
bool internal_linux32_drops(InternalProgram *program, const OwnerDrop *drop);
bool internal_linux32_return_value(InternalProgram *program, const Statement *statement);
bool internal_linux32_place(InternalProgram *program, const Expression *place);
bool internal_linux32_indirect(InternalProgram *program, const Expression *place, const Expression *value, Operator op);
void internal_linux32_bounds(InternalProgram *program, int condition);
void internal_linux32_runtime(InternalProgram *program);
bool internal_linux32_slice(InternalProgram *program, const Expression *value);
bool internal_linux32_type(const Shape *shape);
int internal_linux32_alignment(const Shape *shape);
int internal_linux32_array_width(const Shape *shape);
int internal_linux32_storage(const Shape *shape);
int internal_linux32_field_offset(const StructType *structure, const Field *target);
void internal_linux32_clear(InternalProgram *program, int offset, int size);
void internal_linux32_copy(InternalProgram *program, int size, bool word_aligned);
void internal_linux32_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear);
bool internal_linux32_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset);
bool internal_linux32_assign(InternalProgram *program, const Expression *target, const Expression *value,
                             Operator op, bool replaces);
int internal_linux32_slot(const Function *function, const Symbol *symbol);
bool internal_linux32_initialize(InternalProgram *program, const Shape *shape, int offset, const Expression *value);
bool internal_linux32_index(InternalProgram *program, const Expression *access, const Expression *value, Operator op);
bool internal_linux32_signature(const Function *function);
bool internal_linux32_call_into(InternalProgram *program, const Expression *value, int result, bool indirect);
bool internal_linux32_call(InternalProgram *program, const Expression *value);
void internal_linux32_float_literal(InternalProgram *program, double value, bool single);
void internal_linux32_push_wide(InternalProgram *program);
bool internal_linux32_float_call1(InternalProgram *program, const char *name, bool wide_arg);
bool internal_linux32_float_apply(InternalProgram *program, Operator op, ValueType result_type);
bool internal_linux32_float_compare(InternalProgram *program, const Expression *value, int label);
bool internal_linux32_math_unary(InternalProgram *program, const InternalFunction *entry);
bool internal_linux32_map(InternalProgram *program, const Expression *call);
bool internal_linux32_library_leaf(InternalProgram *program, const InternalFunction *entry);
#endif
bool internal_expression(InternalProgram *program, const Expression *value);
bool internal_riscv64_expression(InternalProgram *program, const Expression *value);
bool internal_riscv64_value(InternalProgram *program, const Expression *value, ValueType type);
bool internal_riscv64_call_into(InternalProgram *program, const Expression *call, int result, bool indirect);
static inline bool internal_riscv64_call(InternalProgram *program, const Expression *call) {
    return internal_riscv64_call_into(program, call, -1, false);
}
bool internal_riscv64_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset);
void internal_riscv64_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear);
int internal_riscv64_array_width(const Shape *shape);
bool internal_riscv64_map(InternalProgram *program, const Expression *call);
void internal_riscv64_map_byte(InternalProgram *program, uint32_t offset, unsigned byte, int mismatch);
int internal_riscv64_parameter_slots(PointerList parameters, bool shapes, int locations[], int *stack_size);
void internal_riscv64_save_parameters(InternalProgram *program);
bool internal_riscv64_array(InternalProgram *program, const Expression *value);
bool internal_riscv64_array_length(InternalProgram *program, const Expression *value, int reg);
bool internal_riscv64_bind_array(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces);
bool internal_riscv64_replace_pointer(InternalProgram *program, const Symbol *symbol, const Expression *value);
bool internal_riscv64_allocate(InternalProgram *program, const Expression *value, bool array);
bool internal_riscv64_slice(InternalProgram *program, const Expression *value);
void internal_riscv64_bounds(InternalProgram *program, int index, int limit, uint32_t condition);
void internal_riscv64_release(InternalProgram *program, int offset);
bool internal_riscv64_drops(InternalProgram *program, const OwnerDrop *drop);
bool internal_riscv64_return_value(InternalProgram *program, const Statement *statement);
void internal_riscv64_runtime(InternalProgram *program);
void internal_riscv64_decimal(InternalProgram *program);
bool internal_riscv64_print(InternalProgram *program, const Function *target, const Expression *value);
void internal_riscv64_text_length(InternalProgram *program);
bool internal_riscv64_place(InternalProgram *program, const Expression *value);
bool internal_riscv64_global(InternalProgram *program, const Symbol *symbol);
int internal_riscv64_storage(const Shape *shape);
void internal_riscv64_clear_stack(InternalProgram *program, int offset, int size);
void internal_riscv64_copy(InternalProgram *program, int size, bool aligned);
bool internal_riscv64_initialize_stack(InternalProgram *program, const Shape *shape, int offset, const Expression *value);
void internal_riscv64_memory(InternalProgram *program, bool load, int reg, int address, ValueType type);
void internal_riscv64_stack_value(InternalProgram *program, bool load, int reg, int offset, ValueType type);
void internal_riscv64_narrow(InternalProgram *program, ValueType type);
void internal_riscv64_scale(InternalProgram *program, int reg, int width);
bool internal_linux_syscall_leaf(InternalProgram *program, const InternalFunction *entry);
bool internal_riscv64_library_leaf(InternalProgram *program, const InternalFunction *entry);
bool internal_riscv64_math_unary(InternalProgram *program, const InternalFunction *entry);
bool internal_riscv64_thread_primitive(InternalProgram *program, const InternalFunction *entry);
void internal_riscv64_output_lock(InternalProgram *program, bool acquire, bool preserve);
void internal_riscv64_find_byte(InternalProgram *program, int label);
void internal_riscv64_copy_bytes(InternalProgram *program, int label);
void internal_riscv64_fill_pixels(InternalProgram *program, int label);
void internal_riscv64_copy_pixels(InternalProgram *program, int label);
void internal_riscv64_json_ascii_end(InternalProgram *program, int label);
void internal_riscv64_write_error(InternalProgram *program, int label);
void internal_riscv64_read_input_byte(InternalProgram *program, int label);
void internal_riscv64_float_op(InternalProgram *program, Riscv64FloatOp op, int reg, int left, int right);
void internal_riscv64_float_literal(InternalProgram *program, int reg, double value, bool single);
bool internal_riscv64_float(InternalProgram *program, const Expression *value, bool single);
bool internal_riscv64_float_binary(InternalProgram *program, const Expression *value);
bool internal_riscv64_float_arithmetic(InternalProgram *program, Operator op);
bool internal_riscv64_float_integer(InternalProgram *program, const Expression *value, ValueType type);
bool internal_riscv64_float_assign(InternalProgram *program, const Symbol *symbol, const Expression *target,
                                   const Expression *value, Operator op);
int internal_riscv64_slot(const Function *function, const Symbol *symbol);
bool internal_riscv64_fixed_array(const Symbol *symbol);
int internal_riscv64_index_slot(const InternalProgram *program, const Expression *value);
bool internal_riscv64_index(InternalProgram *program, const Expression *value);
bool internal_riscv64_assign_place(InternalProgram *program, const Expression *target, const Expression *value, Operator op, bool replaces);
bool internal_pair(InternalProgram *program, const Expression *left, const Expression *right, ValueType type);
bool internal_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op);
bool internal_arithmetic(InternalProgram *program, Operator op, ValueType type);
bool internal_branch_false(InternalProgram *program, const Expression *value, int label);
int internal_condition(Operator op);
int internal_function_label(InternalProgram *program, const Function *function);
void internal_stdout(InternalProgram *program);
void internal_stdout_windows(InternalProgram *program);
void internal_call(InternalProgram *program, int label);
bool internal_arm64_call_into(InternalProgram *program, const Expression *value, int result, bool indirect);
static inline bool internal_arm64_call(InternalProgram *program, const Expression *value) {
    return internal_arm64_call_into(program, value, -1, false);
}
bool internal_arm64_record_call(InternalProgram *program, const Expression *value, const Symbol *target, int offset);
bool internal_arm64_scalar(ValueType type);
bool internal_linux_helper_leaf(InternalProgram *program, const InternalFunction *entry);
bool internal_arm64_library_leaf(InternalProgram *program, const InternalFunction *entry, bool console);
bool internal_arm64_crypto_leaf(InternalProgram *program, const InternalFunction *entry, bool console);
bool internal_arm64_thread_primitive(InternalProgram *program, const InternalFunction *entry);
int internal_arm64_slot(const Function *function, const Symbol *symbol);
int internal_arm64_storage(const Shape *shape, bool reference);
int internal_arm64_parameters(PointerList parameters, bool shapes, int locations[], int *stack_size);
void internal_arm64_parameter(InternalProgram *program, int location, int offset, unsigned size, bool length);
bool internal_arm64_double(InternalProgram *program, const Expression *value);
bool internal_arm64_float_binary(InternalProgram *program, const Expression *value);
bool internal_arm64_float_arithmetic(InternalProgram *program, Operator op);
bool internal_arm64_float_assign(InternalProgram *program, const Expression *target, const Expression *value, Operator op);
bool internal_arm64_float_integer(InternalProgram *program, const Expression *value, ValueType type);
void internal_arm64_float_literal(InternalProgram *program, int reg, double value);
void internal_arm64_float_unary(InternalProgram *program, Arm64FloatUnary operation, int target, int source);
Arm64FloatUnary internal_arm64_math_unary(const Function *function);
void internal_arm64_float_operation(InternalProgram *program, Arm64FloatBinary operation, int left, int right);
void internal_arm64_immediate(InternalProgram *program, int reg, uint64_t bits);
void internal_arm64_stack(InternalProgram *program, bool load, int reg, int offset, unsigned size, bool sign);
bool internal_arm64_place(InternalProgram *program, const Expression *value);
bool internal_arm64_global(InternalProgram *program, const Symbol *symbol);
const InternalGlobal *internal_arm64_global_slot(InternalProgram *program, const Symbol *symbol);
bool internal_arm64_global_value(InternalProgram *program, char *data, uint32_t site, const Shape *shape, const Expression *value);
int internal_string_data(InternalProgram *program, const char *text, size_t length);
bool internal_arm64_array(InternalProgram *program, const Expression *value);
bool internal_arm64_shrink(InternalProgram *program, const Expression *value);
bool internal_arm64_allocate(InternalProgram *program, const Expression *value, bool array);
bool internal_arm64_slice(InternalProgram *program, const Expression *value);
bool internal_arm64_bind_array(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces);
bool internal_arm64_drops(InternalProgram *program, const OwnerDrop *drop);
void internal_arm64_record_owners(InternalProgram *program, const StructType *structure, int offset, bool clear);
void internal_arm64_copy(InternalProgram *program, int size);
void internal_arm64_clear(InternalProgram *program, int offset, int size);
bool internal_arm64_replace_pointer(InternalProgram *program, const Symbol *symbol, const Expression *value);
void internal_arm64_release(InternalProgram *program, int offset);
bool internal_arm64_managed(const Function *function);
bool internal_arm64_return_value(InternalProgram *program, const Statement *statement);
bool internal_arm64_initialize(InternalProgram *program, const Shape *shape, int offset, const Expression *value);
bool internal_arm64_assign(InternalProgram *program, const Expression *target, const Expression *value, Operator op, bool replaces);
void internal_arm64_bounds(InternalProgram *program, int index, int limit, uint32_t condition);
void internal_arm64_runtime(InternalProgram *program);
int darwin_arm64_import_label(InternalProgram *program, const char *symbol);
void darwin_arm64_emit_stubs(InternalProgram *program);
void darwin_arm64_entry(InternalProgram *program, int main_label, bool void_main);
void darwin_arm64_runtime(InternalProgram *program);
bool darwin_arm64_leaf(InternalProgram *program, const InternalFunction *entry);
bool internal_arm64_value(InternalProgram *program, const Expression *value, ValueType type);
void internal_arm64_narrow(InternalProgram *program, ValueType type);
bool internal_arm64_expression(InternalProgram *program, const Expression *value);
bool internal_arm64_map(InternalProgram *program, const Expression *value);
void internal_arm64_map_byte(InternalProgram *program, uint32_t offset, unsigned byte, int mismatch);
bool internal_arm64_binary(InternalProgram *program, const Expression *value);
bool internal_arm64_arithmetic(InternalProgram *program, Operator op, ValueType type);
bool internal_arm64_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op);
bool internal_arm64_print(InternalProgram *program, const Function *target, const Expression *value);
bool internal_arm64_input(InternalProgram *program, const Function *target);
void internal_arm64_write(InternalProgram *program);
void internal_arm64_output_lock(InternalProgram *program, bool acquire, bool preserve);
bool internal_print_literal(InternalProgram *program, const char *bytes, size_t length);
void internal_return(InternalProgram *program, int tail_label);
bool internal_lower_functions(InternalProgram *program, bool console);
bool internal_utf16(TextBuffer *data, const char *text, size_t length);
bool internal_constant(const Expression *value);
bool internal_print(InternalProgram *program, const Expression *call);
typedef enum { INTERNAL_UNSUPPORTED, INTERNAL_CONTINUES, INTERNAL_RETURNS } InternalFlow;

InternalFlow internal_finish_statement(InternalProgram *program, const Statement *statement, InternalFlow flow);
InternalFlow internal_if(InternalProgram *program, const Statement *statement);
InternalFlow internal_loop(InternalProgram *program, const Statement *statement);
InternalFlow internal_arm64_switch(InternalProgram *program, const Statement *statement);
InternalFlow internal_riscv64_switch(InternalProgram *program, const Statement *statement);
#ifdef RAZUM_LINUX32_ENCODER
InternalFlow internal_linux32_switch(InternalProgram *program, const Statement *statement);
#endif
InternalFlow internal_arm64_asm(InternalProgram *program, const char *assembly, const char *path, int line);
InternalFlow internal_riscv64_asm(InternalProgram *program, const char *assembly, const char *path, int line);
void internal_arm64_link_asm(InternalProgram *program, const PointerList *units, TextBuffer *symbols, TextBuffer *names);
void internal_riscv64_link_asm(InternalProgram *program, const PointerList *units, TextBuffer *symbols, TextBuffer *names);
InternalFlow internal_statement(InternalProgram *program, const Statement *statement);
TextBuffer emit_internal_program(const Program *program, TargetCPU cpu, const Program *runtime, const PointerList *units, const char **listing);
TextBuffer emit_arm64_library(const Program *program, const char *shared_name, const Program *runtime, const PointerList *units, const char **listing);
TextBuffer emit_riscv64_library(const Program *program, const char *shared_name, const Program *runtime, const PointerList *units, const char **listing);
#ifdef RAZUM_LINUX32_ENCODER
TextBuffer emit_linux32_library(const Program *program, TargetCPU cpu, const char *shared_name, const Program *runtime, const PointerList *units, const char **listing);
bool win32_full_leaf(InternalProgram *program, const InternalFunction *entry);
TextBuffer emit_win32_full_program(const Program *program, const char *dll_name, const Program *runtime,
                                   const PointerList *units, const char **listing);
#endif
#ifdef RAZUM_ARM64_ENCODER
bool darwin_arm64_dl_leaf(InternalProgram *program, const InternalFunction *entry);
bool bsd_arm64_leaf(InternalProgram *program, const InternalFunction *entry);
bool uefi_arm64_leaf(InternalProgram *program, const InternalFunction *entry);
TextBuffer emit_uefi_arm64_program(const Program *program, const Program *runtime,
                                   const PointerList *units, const char **listing);
bool winarm64_leaf(InternalProgram *program, const InternalFunction *entry);
TextBuffer emit_winarm64_full_program(const Program *program, const char *dll_name, const Program *runtime,
                                      const PointerList *units, const char **listing);
#endif
#ifdef RAZUM_RISCV64_ENCODER
bool bsd_riscv64_leaf(InternalProgram *program, const InternalFunction *entry);
#endif
#endif
