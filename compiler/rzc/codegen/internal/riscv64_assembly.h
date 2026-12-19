#pragma once

#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
typedef struct {
    unsigned number;
    bool floating;
} Riscv64AsmRegister;

typedef struct {
    char *name;
    char *operands[4];
    int count;
} Riscv64AsmInstruction;

bool riscv64_asm_register(const char *text, Riscv64AsmRegister *reg);
int riscv64_asm_ir_register(unsigned number);
bool riscv64_asm_immediate(const char *text, int64_t *value, uint64_t *bits, bool *negative);
bool riscv64_asm_memory(const InternalProgram *program, char *text, Riscv64AsmRegister reg, bool load, bool wide, uint32_t *word);
bool riscv64_asm_branch(InternalProgram *program, const Riscv64AsmInstruction *instruction, const char *scope, const char *path, int line);
bool riscv64_asm_instruction(InternalProgram *program, const Riscv64AsmInstruction *instruction);

static inline void riscv64_asm_word(InternalProgram *program, uint32_t word) {
    internal_instruction(program, ENCODER_RISCV64_ASM_WORD, 0, word);
}
#endif
