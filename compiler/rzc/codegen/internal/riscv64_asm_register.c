#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <ctype.h>
#include <string.h>

static bool parse_index(const char *text, unsigned max_value, unsigned *result) {
    if (!isdigit((unsigned char)*text)) {
        return false;
    }
    unsigned value = (unsigned)(*text++ - '0');
    if (isdigit((unsigned char)*text)) {
        if (value == 0) {
            return false;
        }
        value = value * 10U + (unsigned)(*text++ - '0');
    }
    if (*text != '\0' || value > max_value) {
        return false;
    }
    *result = value;
    return true;
}

bool riscv64_asm_register(const char *text, Riscv64AsmRegister *reg) {
    static const struct {
        const char *name;
        unsigned number;
    } integer_names[] = {
        {"zero", 0}, {"ra", 1}, {"sp", 2}, {"gp", 3}, {"tp", 4}, {"fp", 8},
        {"t0", 5}, {"t1", 6}, {"t2", 7}, {"t3", 28}, {"t4", 29}, {"t5", 30}, {"t6", 31},
        {"s0", 8}, {"s1", 9}, {"s2", 18}, {"s3", 19}, {"s4", 20}, {"s5", 21},
        {"s6", 22}, {"s7", 23}, {"s8", 24}, {"s9", 25}, {"s10", 26}, {"s11", 27},
        {"a0", 10}, {"a1", 11}, {"a2", 12}, {"a3", 13}, {"a4", 14}, {"a5", 15}, {"a6", 16}, {"a7", 17},
    };
    unsigned number = 0;
    if (text[0] == 'x' && parse_index(text + 1, 31U, &number)) {
        *reg = (Riscv64AsmRegister){number, false};
        return true;
    }
    if (text[0] == 'f' && parse_index(text + 1, 31U, &number)) {
        *reg = (Riscv64AsmRegister){number, true};
        return true;
    }
    for (size_t index = 0; index < sizeof integer_names / sizeof integer_names[0]; index++) {
        if (strcmp(text, integer_names[index].name) == 0) {
            *reg = (Riscv64AsmRegister){integer_names[index].number, false};
            return true;
        }
    }
    if (text[0] == 'f') {
        if (text[1] == 'a' && parse_index(text + 2, 7U, &number)) {
            *reg = (Riscv64AsmRegister){10U + number, true};
            return true;
        }
        if (text[1] == 't' && parse_index(text + 2, 11U, &number)) {
            *reg = (Riscv64AsmRegister){number < 8U ? number : 20U + number, true};
            return true;
        }
        if (text[1] == 's' && parse_index(text + 2, 11U, &number)) {
            *reg = (Riscv64AsmRegister){number < 2U ? 8U + number : 16U + number, true};
            return true;
        }
    }
    return false;
}
#endif
