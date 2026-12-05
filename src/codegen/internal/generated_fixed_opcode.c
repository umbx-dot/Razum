#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_fixed_opcode(InternalProgram *program, const char *name) {
    static const struct {
        const char *name;
        uint32_t opcode;
        unsigned width;
    } operations[] = {
        {"cbw", 0x9866, 2}, {"cwde", 0x98, 1}, {"cdqe", 0x9848, 2}, {"cwd", 0x9966, 2},
        {"leave", 0xc9, 1}, {"lahf", 0x9f, 1}, {"sahf", 0x9e, 1},
        {"pushfq", 0x9c, 1}, {"popfq", 0x9d, 1}, {"cld", 0xfc, 1}, {"std", 0xfd, 1}, {"cmc", 0xf5, 1},
        {"int3", 0xcc, 1}, {"hlt", 0xf4, 1}, {"fwait", 0x9b, 1}, {"wait", 0x9b, 1},
        {"endbr64", 0xfa1e0ff3, 4}, {"rdtscp", 0xf9010f, 3},
        {"lfence", 0xe8ae0f, 3}, {"mfence", 0xf0ae0f, 3}, {"sfence", 0xf8ae0f, 3}
    };
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(operations[index].name, name) == 0) {
            int width = (int)operations[index].width;
            uint32_t opcode = operations[index].opcode;
            if (width == 3) {
                internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, opcode & UINT16_MAX, 0);
                opcode >>= 16;
                width = 1;
            }
            internal_instruction_extra(program, ENCODER_CODE_LITERAL, width, opcode, 0);
            return true;
        }
    }
    return false;
}
#endif
