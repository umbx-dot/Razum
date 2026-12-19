#pragma once

#include "codegen/internal/internal.h"

#if defined(RAZUM_ARM64_ENCODER) || defined(RAZUM_RISCV64_ENCODER)
typedef enum {
    ARM64_ASM_REFERENCE, ARM64_ASM_DEFINITION, ARM64_ASM_EXTERNAL
} Arm64AsmLabelUse;

typedef struct {
    const char *name;
    const char *scope;
    const char *path;
    int line;
    int number;
    bool defined;
    bool referenced;
    bool external;
} Arm64AsmLabel;

int arm64_asm_label(InternalProgram *program, const char *name, const char *scope, const char *path, int line, Arm64AsmLabelUse use);
#endif

#ifdef RAZUM_ARM64_ENCODER
typedef struct {
    unsigned number;
    char kind;
    bool stack;
} Arm64AsmRegister;

typedef struct {
    char *name;
    char *operands[4];
    int count;
} Arm64AsmInstruction;

bool arm64_asm_register(const char *text, Arm64AsmRegister *reg);
bool arm64_asm_immediate(const char *text, uint64_t *value);
bool arm64_asm_memory(const InternalProgram *program, char *text, Arm64AsmRegister reg, bool load, uint32_t *word);
bool arm64_asm_instruction(InternalProgram *program, const Arm64AsmInstruction *instruction);
bool arm64_asm_branch(InternalProgram *program, const Arm64AsmInstruction *instruction, const char *scope, const char *path, int line);

static inline void arm64_asm_word(InternalProgram *program, uint32_t word) {
    internal_instruction(program, ENCODER_ARM64_ASM_WORD, 0, word);
}
#endif
