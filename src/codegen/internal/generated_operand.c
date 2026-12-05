#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static bool constant(const GeneratedAssembly *assembly, const char *text, uint64_t *value) {
    if (generated_integer(text, value)) {
        return true;
    }
    const PointerList *constants = text[0] == '.' ? &assembly->constants :
                                   strncmp(text, "rz@", 3) == 0 ? &assembly->runtime_constants : NULL;
    if (constants != NULL) {
        for (int index = 0; index < constants->count; index++) {
            const GeneratedSymbol *symbol = LIST_AT(*constants, GeneratedSymbol, index);
            if (strcmp(symbol->name, text) == 0) {
                *value = (uint64_t)(int64_t)symbol->value;
                return true;
            }
        }
    }
    if (*text != '\0' && ((*text >= '0' && *text <= '9') || strchr("(+-~!\"'`", *text) != NULL)) {
        return assembly_integer_expression(text, value);
    }
    return false;
}

static bool address_register(char *text, GeneratedOperand *operand, uint64_t *factor) {
    char initial = assembly_ascii_lower(*text);
    if (initial >= 'a' && initial <= 'z' && generated_register(text, operand) &&
        operand->kind == GENERATED_REGISTER && operand->width >= 4) {
        *factor = 0;
        return true;
    }
    char *star = strchr(text, '*');
    if (star == NULL) {
        return false;
    }
    char *before = star;
    while (before > text && (before[-1] == ' ' || before[-1] == '\t')) {
        before--;
    }
    char saved = *before;
    *before = '\0';
    char *right = generated_trim(star + 1);
    bool valid = (generated_register(text, operand) && generated_integer(right, factor)) ||
                 (generated_integer(text, factor) && generated_register(right, operand));
    *before = saved;
    return valid && operand->kind == GENERATED_REGISTER && operand->width >= 4 && *factor != 0;
}

static bool add_address_register(int reg, uint64_t factor, int *base, int *index, uint64_t *scale) {
    if (factor == 0 && *base < 0) {
        *base = reg;
    } else if (*index < 0) {
        *index = reg;
        *scale = factor == 0 ? 1 : factor;
    } else {
        return false;
    }
    return true;
}

static bool finalize_address(GeneratedOperand *operand, int base, int index, uint64_t scale, bool no_split) {
    if (base < 0 && index >= 0) {
        if (scale == 1 && (!no_split || (index & 7) == 4)) {
            base = index;
            index = -1;
        } else if ((scale == 2 && !no_split) || scale == 3 || scale == 5 || scale == 9) {
            base = index;
            scale--;
        }
    }
    if (index == 4 && scale == 1 && base >= 0) {
        index = base;
        base = 4;
    }
    if (index >= 0 && (index == 4 || (scale != 1 && scale != 2 && scale != 4 && scale != 8))) {
        return false;
    }
    operand->absolute = base < 0 && operand->symbol == 0;
    operand->reg = base < 0 ? 0 : base;
    operand->index = index + 1;
    operand->scale = index < 0 ? 0 : scale == 8 ? 3 : scale == 4 ? 2 : scale == 2 ? 1 : 0;
    return true;
}

static bool add_displacement(GeneratedAssembly *assembly, const char *term, char sign, int64_t *displacement) {
    uint64_t value;
    if (!constant(assembly, term, &value) || (value > UINT32_MAX && value < UINT64_MAX - INT32_MAX)) {
        return false;
    }
    int64_t addend = value <= UINT32_MAX ? (int64_t)value : -(int64_t)(0 - value);
    *displacement += sign == '-' ? -addend : addend;
    return *displacement >= INT32_MIN && *displacement <= UINT32_MAX;
}

static GeneratedOperand memory(GeneratedAssembly *assembly, char *text, int width) {
    GeneratedOperand operand = {0};
    size_t length = strlen(text);
    if (length < 3 || text[length - 1] != ']') {
        return operand;
    }
    text[length - 1] = '\0';
    text = generated_trim(text + 1);
    int flags = generated_address_prefix(&text);
    if (flags < 0) {
        return operand;
    }
    bool relative = (flags & ADDRESS_RELATIVE) != 0;
    bool absolute = (flags & ADDRESS_ABSOLUTE) != 0;
    bool no_split = (flags & ADDRESS_NO_SPLIT) != 0;
    int base = -1;
    int index = -1;
    int address_width = 0;
    uint64_t scale = 0;
    int64_t displacement = 0;
    char operation = '+';
    bool first = true;
    for (char *term = text; term != NULL; first = false) {
        char *split = strpbrk(term + (first && (*term == '+' || *term == '-')), "+-");
        char following = split == NULL ? '\0' : *split;
        if (split != NULL) {
            *split++ = '\0';
        }
        term = generated_trim(term);
        GeneratedOperand reg;
        uint64_t factor;
        if (address_register(term, &reg, &factor)) {
            if (relative || operand.symbol != 0 || operation == '-' ||
                (address_width != 0 && address_width != reg.width) ||
                !add_address_register(reg.reg, factor, &base, &index, &scale)) {
                return (GeneratedOperand){0};
            }
            address_width = reg.width;
        } else {
            GeneratedSymbol *symbol = first && !absolute && !no_split ? generated_label(assembly, term) : NULL;
            if (symbol != NULL) {
                operand.symbol = symbol->value + 1;
            } else if (!add_displacement(assembly, term, operation, &displacement)) {
                return (GeneratedOperand){0};
            }
        }
        term = split;
        operation = following;
    }
    operand.address32 = address_width == 4;
    if (operand.address32 && displacement > INT32_MAX) {
        displacement -= INT64_C(1) << 32;
    }
    if (!finalize_address(&operand, base, index, scale, no_split) || (relative && operand.symbol == 0) ||
        (!operand.absolute && displacement > INT32_MAX)) {
        return (GeneratedOperand){0};
    }
    if (!operand.absolute && operand.symbol == 0) {
        if ((flags & ADDRESS_DISPLACEMENT_BYTE) != 0) {
            if (displacement < INT8_MIN || displacement > INT8_MAX) {
                return (GeneratedOperand){0};
            }
            operand.displacement_width = 1;
        } else if ((flags & ADDRESS_DISPLACEMENT_DWORD) != 0) {
            operand.displacement_width = 4;
        }
    }
    operand.kind = GENERATED_MEMORY;
    operand.width = width;
    operand.displacement = (int32_t)(displacement <= INT32_MAX ? displacement : displacement - (INT64_C(1) << 32));
    return operand;
}

GeneratedOperand generated_operand(GeneratedAssembly *assembly, char *text) {
    GeneratedOperand operand = {0};
    text = generated_trim(text);
    int width = 0;
    if (assembly_word_matches(text, "qword ", 6) || assembly_word_matches(text, "dword ", 6)) {
        width = assembly_ascii_lower(text[0]) == 'q' ? 8 : 4;
        text = generated_trim(text + 6);
    } else if (assembly_word_matches(text, "byte ", 5) || assembly_word_matches(text, "word ", 5)) {
        width = assembly_ascii_lower(text[0]) == 'b' ? 1 : 2;
        text = generated_trim(text + 5);
    }
    if (*text == '[') {
        return memory(assembly, text, width);
    }
    if (width == 0 && !generated_register(text, &operand) && constant(assembly, text, &operand.immediate)) {
        operand.kind = GENERATED_IMMEDIATE;
    }
    return operand;
}

GeneratedOperand generated_x87_operand(GeneratedAssembly *assembly, char *text) {
    text = generated_trim(text);
    if (assembly_word_matches(text, "tword ", 6)) {
        text = generated_trim(text + 6);
        return *text == '[' ? memory(assembly, text, 10) : (GeneratedOperand){0};
    }
    return generated_operand(assembly, text);
}
#endif
