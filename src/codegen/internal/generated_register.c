#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static int vector_register(const char *number) {
    if (number[0] < '0' || number[0] > '9') {
        return -1;
    }
    if (number[1] == '\0') {
        return number[0] - '0';
    }
    return number[0] == '1' && number[1] >= '0' && number[1] <= '5' && number[2] == '\0' ?
        number[1] - '0' + 10 : -1;
}

bool generated_register(const char *text, GeneratedOperand *operand) {
    char name[6];
    size_t length = 0;
    bool uppercase = false;
    while (length < sizeof name - 1 && text[length] != '\0') {
        uppercase |= text[length] >= 'A' && text[length] <= 'Z';
        length++;
    }
    if (text[length] != '\0') {
        return false;
    }
    if (uppercase) {
        for (size_t index = 0; index < length; index++) {
            name[index] = assembly_ascii_lower(text[index]);
        }
        name[length] = '\0';
        text = name;
    }
    if (strncmp(text, "st", 2) == 0 && text[2] >= '0' && text[2] <= '7' && text[3] == 0) {
        *operand = (GeneratedOperand){.kind = GENERATED_FLOAT_STACK, .reg = text[2] - '0'};
        return true;
    }
    bool ymm = strncmp(text, "ymm", 3) == 0;
    int vector = ymm || strncmp(text, "xmm", 3) == 0 ? vector_register(text + 3) : -1;
    if (vector >= 0) {
        *operand = (GeneratedOperand){.kind = GENERATED_VECTOR, .reg = vector, .width = ymm ? 32 : 0};
        return true;
    }
    static const char *const byte_registers[] = {
        "al", "cl", "dl", "bl", "spl", "bpl", "sil", "dil", "r8b", "r9b", "r10b", "r11b", "r12b", "r13b", "r14b", "r15b"
    };
    for (int reg = 0; reg < 16; reg++) {
        if (strcmp(text, byte_registers[reg]) == 0) {
            int code = reg >= 4 && reg < 8 ? reg | GENERATED_BYTE_REX : reg;
            *operand = (GeneratedOperand){.kind = GENERATED_REGISTER, .reg = code, .width = 1};
            return true;
        }
    }
    static const char *const high_byte_registers[] = {"ah", "ch", "dh", "bh"};
    for (int reg = 0; reg < 4; reg++) {
        if (strcmp(text, high_byte_registers[reg]) == 0) {
            *operand = (GeneratedOperand){.kind = GENERATED_REGISTER, .reg = (reg + 4) | GENERATED_BYTE_HIGH, .width = 1};
            return true;
        }
    }
    static const char *const registers[][16] = {
        {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi",
         "r8d", "r9d", "r10d", "r11d", "r12d", "r13d", "r14d", "r15d"},
        {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
         "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"},
        {"ax", "cx", "dx", "bx", "sp", "bp", "si", "di",
         "r8w", "r9w", "r10w", "r11w", "r12w", "r13w", "r14w", "r15w"}
    };
    static const int sizes[] = {4, 8, 2};
    for (int width = 0; width < 3; width++) {
        for (int reg = 0; reg < 16; reg++) {
            if (strcmp(text, registers[width][reg]) == 0) {
                *operand = (GeneratedOperand){.kind = GENERATED_REGISTER, .reg = reg, .width = sizes[width]};
                return true;
            }
        }
    }
    return false;
}
static bool requires_rex(GeneratedOperand operand) {
    return operand.width == 8 || (operand.reg & GENERATED_BYTE_REX) != 0 ||
           (operand.reg & GENERATED_REGISTER_CODE) >= 8 || operand.index > 8;
}

bool generated_byte_registers_compatible(GeneratedOperand left, GeneratedOperand right) {
    return ((left.reg & GENERATED_BYTE_HIGH) == 0 || !requires_rex(right)) &&
           ((right.reg & GENERATED_BYTE_HIGH) == 0 || !requires_rex(left));
}
#endif
