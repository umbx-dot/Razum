#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

#include "codegen/internal/generated_assembly.h"

static const Symbol *stack_symbol(const Function *function, const char *name) {
    const Symbol *result = NULL;
    for (int index = 0; index < function->parameters.count + function->locals.count; index++) {
        const Symbol *symbol = index < function->parameters.count
            ? LIST_AT(function->parameters, Parameter, index)->symbol
            : LIST_AT(function->locals, Symbol, index - function->parameters.count);
        if (strcmp(symbol->name, name) == 0) {
            if (result != NULL) {
                return NULL;
            }
            result = symbol;
        }
    }
    return result;
}

bool riscv64_asm_memory(const InternalProgram *program, char *text, Riscv64AsmRegister reg, bool load, bool wide, uint32_t *word) {
    if (reg.floating) {
        return false;
    }
    size_t length = strlen(text);
    char *base_text = NULL;
    char *displacement = NULL;
    if (length >= 3 && text[0] == '[' && text[length - 1] == ']') {
        text[length - 1] = '\0';
        base_text = text + 1;
        displacement = strpbrk(base_text, ",+");
        if (displacement != NULL) {
            *displacement = '\0';
            displacement = generated_trim(displacement + 1);
        }
        base_text = generated_trim(base_text);
    } else {
        char *open = strchr(text, '(');
        if (open == NULL || text[length - 1] != ')') {
            return false;
        }
        *open = '\0';
        text[length - 1] = '\0';
        displacement = generated_trim(text);
        if (*displacement == '\0') {
            displacement = NULL;
        }
        base_text = generated_trim(open + 1);
    }
    Riscv64AsmRegister base;
    if (!riscv64_asm_register(base_text, &base) || base.floating) {
        return false;
    }
    int64_t offset = 0;
    if (displacement != NULL && *displacement == '.' && base.number == 2U && program->function != NULL) {
        const Symbol *symbol = stack_symbol(program->function, displacement + 1);
        int slot = symbol == NULL ? -1 : internal_local(program, symbol);
        if (slot < 0) {
            return false;
        }
        offset = slot;
    } else if (displacement != NULL && !riscv64_asm_immediate(displacement, &offset, NULL, NULL)) {
        return false;
    }
    if (offset < -2048 || offset > 2047) {
        return false;
    }
    uint32_t imm = (uint32_t)offset & UINT32_C(0xfff);
    uint32_t funct3 = wide ? UINT32_C(0x3000) : UINT32_C(0x2000);
    if (load) {
        *word = UINT32_C(0x00000003) | funct3 | (reg.number << 7) | (base.number << 15) | (imm << 20);
    } else {
        *word = UINT32_C(0x00000023) | funct3 | (base.number << 15) | (reg.number << 20) |
                ((imm & UINT32_C(0xfe0)) << 20) | ((imm & UINT32_C(0x1f)) << 7);
    }
    return true;
}
#endif
