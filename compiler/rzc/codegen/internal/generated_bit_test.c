#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static int bit_test_operation(const char *name) {
    static const char *const names[] = {"bt", "bts", "btr", "btc"};
    for (int index = 0; index < 4; index++) {
        if (strcmp(name, names[index]) == 0) {
            return index;
        }
    }
    return -1;
}

bool generated_bit_test(GeneratedAssembly *assembly, const char *name, char *arguments, bool locked) {
    int operation = bit_test_operation(name);
    char *index_text = strchr(arguments, ',');
    if (operation < 0 || (locked && operation == 0) || index_text == NULL) {
        return false;
    }
    *index_text++ = '\0';
    GeneratedOperand target = generated_operand(assembly, arguments);
    if (target.kind != GENERATED_MEMORY && (locked || target.kind != GENERATED_REGISTER)) {
        return false;
    }
    GeneratedOperand index = generated_operand(assembly, index_text);
    bool immediate = index.kind == GENERATED_IMMEDIATE;
    int width = target.width;
    if (immediate) {
        if (index.immediate > UINT8_MAX) {
            return false;
        }
        width = width == 0 ? 2 : width;
    } else {
        if (index.kind != GENERATED_REGISTER || (width != 0 && width != index.width)) {
            return false;
        }
        width = index.width;
    }
    if (width != 2 && width != 4 && width != 8) {
        return false;
    }
    target.width = width;
    int opcode = immediate ? 0x1ba : 0x1a3 + 8 * operation;
    if (width == 2) {
        opcode |= 3 << 9;
    }
    int field = immediate ? 4 + operation : index.reg;
    uint32_t literal = immediate ? (uint32_t)index.immediate : 0;
    if (locked) {
        generated_modrm_locked(&assembly->program, opcode, field, target, immediate, literal);
    } else {
        generated_modrm(&assembly->program, opcode, field, target, immediate, literal);
    }
    return true;
}
#endif
