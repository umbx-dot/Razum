#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "codegen/internal/generated_assembly.h"

static const Symbol *stack_symbol(const Function *function, const char *name) {
    const Symbol *result = NULL;
    for (int index = 0; index < function->parameters.count + function->locals.count; index++) {
        const Symbol *symbol = index < function->parameters.count ? LIST_AT(function->parameters, Parameter, index)->symbol :
                               LIST_AT(function->locals, Symbol, index - function->parameters.count);
        if (strcmp(symbol->name, name) == 0) {
            if (result != NULL) {
                return NULL;
            }
            result = symbol;
        }
    }
    return result;
}

bool arm64_asm_memory(const InternalProgram *program, char *text, Arm64AsmRegister reg, bool load, uint32_t *word) {
    size_t length = strlen(text);
    if (length < 3 || text[0] != '[' || text[length - 1] != ']' || reg.stack) {
        return false;
    }
    text[length - 1] = '\0';
    char *base_text = text + 1;
    char *displacement = strpbrk(base_text, ",+");
    if (displacement != NULL) {
        *displacement = '\0';
        displacement = generated_trim(displacement + 1);
    }
    Arm64AsmRegister base;
    if (!arm64_asm_register(generated_trim(base_text), &base) || base.kind != 'x' || (base.number == 31 && !base.stack)) {
        return false;
    }
    uint64_t offset = 0;
    if (displacement != NULL && *displacement == '.' && base.stack && program->function != NULL) {
        const Symbol *symbol = stack_symbol(program->function, displacement + 1);
        int slot = symbol == NULL ? -1 : internal_arm64_slot(program->function, symbol);
        if (slot < 0) {
            return false;
        }
        offset = (uint64_t)slot;
    } else if (displacement != NULL && !arm64_asm_immediate(displacement, &offset)) {
        return false;
    }
    unsigned size = reg.kind == 'x' || reg.kind == 'd' ? 8U : 4U;
    if (offset > 4095U * size || offset % size != 0) {
        return false;
    }
    uint32_t operation = size == 8 ? UINT32_C(0xf9000000) : UINT32_C(0xb9000000);
    if (reg.kind == 'd' || reg.kind == 's') {
        operation |= UINT32_C(0x04000000);
    }
    if (load) {
        operation |= UINT32_C(0x00400000);
    }
    *word = operation | ((uint32_t)(offset / size) << 10) | (base.number << 5) | reg.number;
    return true;
}
#endif
