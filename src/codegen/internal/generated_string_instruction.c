#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_string_instruction(InternalProgram *program, const char *name, uint32_t repeat) {
    size_t length = strlen(name);
    if (length != 4 && length != 5) {
        return false;
    }
    char suffix = name[length - 1];
    if (suffix != 'b' && suffix != 'w' && suffix != 'd' && suffix != 'q') {
        return false;
    }
    static const struct {
        const char *name;
        size_t length;
        uint32_t byte_opcode;
        bool qword;
    } families[] = {
        {"movs", 4, 0xa4, true}, {"cmps", 4, 0xa6, true}, {"stos", 4, 0xaa, true},
        {"lods", 4, 0xac, true}, {"scas", 4, 0xae, true}, {"ins", 3, 0x6c, false}, {"outs", 4, 0x6e, false},
    };
    for (size_t index = 0; index < sizeof families / sizeof *families; index++) {
        if (families[index].length + 1 != length || memcmp(name, families[index].name, length - 1) != 0) {
            continue;
        }
        if (suffix == 'q' && !families[index].qword) {
            return false;
        }
        uint32_t opcode = families[index].byte_opcode + (suffix != 'b');
        if (suffix == 'w' && repeat != 0) {
            internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x66, 0);
        }
        if (suffix == 'q' && repeat != 0) {
            internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, repeat, 0);
        }
        uint32_t prefix = suffix == 'q' ? 0x48 : repeat != 0 ? repeat : suffix == 'w' ? 0x66 : 0;
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, prefix == 0 ? 1 : 2,
                                   prefix == 0 ? opcode : prefix | (opcode << 8), 0);
        return true;
    }
    return false;
}
#endif
