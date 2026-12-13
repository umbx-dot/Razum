#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <ctype.h>
#include <string.h>

bool arm64_asm_register(const char *text, Arm64AsmRegister *reg) {
    if (strcmp(text, "sp") == 0 || strcmp(text, "wsp") == 0) {
        *reg = (Arm64AsmRegister){31, text[0] == 's' ? 'x' : 'w', true};
        return true;
    }
    if (strcmp(text, "xzr") == 0 || strcmp(text, "wzr") == 0) {
        *reg = (Arm64AsmRegister){31, text[0], false};
        return true;
    }
    char kind = *text++;
    if ((kind != 'x' && kind != 'w' && kind != 'd' && kind != 's') || !isdigit((unsigned char)*text)) {
        return false;
    }
    unsigned number = (unsigned)(*text++ - '0');
    if (isdigit((unsigned char)*text)) {
        number = number * 10 + (unsigned)(*text++ - '0');
    }
    if (*text != '\0' || number > ((kind == 'd' || kind == 's') ? 31U : 30U)) {
        return false;
    }
    *reg = (Arm64AsmRegister){number, kind, false};
    return true;
}
#endif
