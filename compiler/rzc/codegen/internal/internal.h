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
    ENCODER_LINUX_EXIT, ENCODER_LINUX_WRITE_STDOUT, ENCODER_ARM64_SET_CONDITION
} EncoderOperation;

enum {
    ENCODER_RAX = 0, ENCODER_RCX = 1, ENCODER_RDX = 2, ENCODER_RBX = 3, ENCODER_RSP = 4, ENCODER_RSI = 6, ENCODER_RDI = 7,
    ENCODER_R8 = 8, ENCODER_R9 = 9, ENCODER_R12 = 12, ENCODER_R13 = 13,
    ENCODER_LINK_REGISTER = 30, ENCODER_ARM64_FIRST_ARGUMENT = 32, ENCODER_ARM64_ARGUMENTS = 8,
    ENCODER_EQUAL = 4, ENCODER_NOT_EQUAL = 5, ENCODER_ABOVE = 7, ENCODER_LESS = 12, ENCODER_GREATER_EQUAL = 13,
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

typedef struct {
    const Function *function;
    int label;
} InternalFunction;

typedef struct {
    PointerList functions;
    int label_count;
    const Function *function;
    int frame;
    int spills;
    int loop_end;
    int loop_continue;
    TextBuffer instructions;
    size_t extra_code_padding;
    TextBuffer data;
    TextBuffer imports;
    TextBuffer import_libraries;
    TextBuffer import_symbols;
    bool writes;
    bool optimize;
    bool windows;
    TargetCPU cpu;
    bool window_program;
    bool arguments;
    bool separate_data;
    bool readonly;
} InternalProgram;

static inline uint64_t internal_import_reserve(const InternalProgram *program, size_t library_count, size_t import_count) {
    return 1024 + program->imports.length + 36 * (uint64_t)library_count + 19 * (uint64_t)import_count;
}


void internal_instruction(InternalProgram *program, EncoderOperation operation, int first, uint32_t second);
void internal_instruction_extra(InternalProgram *program, EncoderOperation operation, int first, uint32_t second, uint32_t extra);
void internal_console_entry(InternalProgram *program, int main_label, int argument_label, int flush_label);
TextBuffer internal_image(InternalProgram *program);
int internal_label(InternalProgram *program);
int internal_local(const InternalProgram *program, const Symbol *symbol);
bool internal_expression(InternalProgram *program, const Expression *value);
bool internal_pair(InternalProgram *program, const Expression *left, const Expression *right);
bool internal_store(InternalProgram *program, const Symbol *symbol, const Expression *value, Operator op);
bool internal_arithmetic(InternalProgram *program, Operator op);
bool internal_branch_false(InternalProgram *program, const Expression *value, int label);
int internal_condition(Operator op);
int internal_function_label(InternalProgram *program, const Function *function);
void internal_stdout(InternalProgram *program);
void internal_stdout_windows(InternalProgram *program);
void internal_call(InternalProgram *program, int label);
bool internal_arm64_call(InternalProgram *program, const Expression *value);
bool internal_arm64_boolean(InternalProgram *program, const Expression *value);
bool internal_arm64_scalar(ValueType type);
void internal_return(InternalProgram *program, int tail_label);
bool internal_lower_functions(InternalProgram *program, bool console);
bool internal_utf16(TextBuffer *data, const char *text, size_t length);
bool internal_constant(const Expression *value);
bool internal_print(InternalProgram *program, const Expression *call);
typedef enum { INTERNAL_UNSUPPORTED, INTERNAL_CONTINUES, INTERNAL_RETURNS } InternalFlow;

InternalFlow internal_if(InternalProgram *program, const Statement *statement);
InternalFlow internal_loop(InternalProgram *program, const Statement *statement);
InternalFlow internal_statement(InternalProgram *program, const Statement *statement);
TextBuffer emit_internal_program(const Program *program, TargetCPU cpu);
TextBuffer emit_arm64_library(const Program *program, const char *shared_name);
#endif
