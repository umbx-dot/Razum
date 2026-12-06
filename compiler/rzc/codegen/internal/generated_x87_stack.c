#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static void emit_stack_opcode(InternalProgram *program, unsigned opcode, unsigned reg) {
    internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, opcode | (reg << 8), 0);
}

bool generated_x87_stack(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right) {
    if (right.kind == GENERATED_INVALID && left.kind == GENERATED_REGISTER && left.width == 2 && left.reg == ENCODER_RAX) {
        bool wait = strcmp(name, "fstsw") == 0;
        if (wait || strcmp(name, "fnstsw") == 0) {
            if (wait) {
                internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x9b, 0);
            }
            emit_stack_opcode(program, 0xe0df, 0);
            return true;
        }
    }
    if ((left.kind != GENERATED_INVALID && left.kind != GENERATED_FLOAT_STACK) ||
        (right.kind != GENERATED_INVALID && right.kind != GENERATED_FLOAT_STACK)) {
        return false;
    }
    bool implicit = left.kind == GENERATED_INVALID;
    bool pair = right.kind == GENERATED_FLOAT_STACK;
    unsigned first = implicit ? 1u : (unsigned)left.reg;
    unsigned second = pair ? (unsigned)right.reg : 0u;
    static const struct {
        const char *name;
        unsigned encoding;
        bool pair;
    } transfers[] = {
        {"fld", 0xc0d9, false}, {"fst", 0xd0dd, false}, {"fstp", 0xd8dd, false},
        {"ffree", 0xc0dd, false}, {"ffreep", 0xc0df, false}, {"fxch", 0xc8d9, true},
        {"fcom", 0xd0d8, true}, {"fcomp", 0xd8d8, true}, {"fucom", 0xe0dd, true}, {"fucomp", 0xe8dd, true},
        {"fcomi", 0xf0db, true}, {"fucomi", 0xe8db, true}, {"fcomip", 0xf0df, true}, {"fucomip", 0xe8df, true},
        {"fcmovb", 0xc0da, true}, {"fcmove", 0xc8da, true}, {"fcmovbe", 0xd0da, true}, {"fcmovu", 0xd8da, true},
        {"fcmovnb", 0xc0db, true}, {"fcmovne", 0xc8db, true}, {"fcmovnbe", 0xd0db, true}, {"fcmovnu", 0xd8db, true}
    };
    for (size_t index = 0; index < sizeof transfers / sizeof *transfers; index++) {
        if (strcmp(name, transfers[index].name) == 0) {
            bool reversed = pair && second == 0 && strcmp(name, "fxch") == 0;
            if (pair && (!transfers[index].pair || (first != 0 && !reversed))) {
                return false;
            }
            emit_stack_opcode(program, transfers[index].encoding, pair && !reversed ? second : first);
            return true;
        }
    }
    static const struct {
        const char *name;
        unsigned into_top;
        unsigned from_top;
        bool pop;
    } arithmetic[] = {
        {"fadd", 0xc0d8, 0xc0dc, false}, {"faddp", 0, 0xc0de, true},
        {"fmul", 0xc8d8, 0xc8dc, false}, {"fmulp", 0, 0xc8de, true},
        {"fsub", 0xe0d8, 0xe8dc, false}, {"fsubp", 0, 0xe8de, true},
        {"fsubr", 0xe8d8, 0xe0dc, false}, {"fsubrp", 0, 0xe0de, true},
        {"fdiv", 0xf0d8, 0xf8dc, false}, {"fdivp", 0, 0xf8de, true},
        {"fdivr", 0xf8d8, 0xf0dc, false}, {"fdivrp", 0, 0xf0de, true}
    };
    for (size_t index = 0; index < sizeof arithmetic / sizeof *arithmetic; index++) {
        if (strcmp(name, arithmetic[index].name) != 0) {
            continue;
        }
        if (implicit) {
            emit_stack_opcode(program, (arithmetic[index].from_top & 0xff00u) | 0xdeu, 1);
        } else if (arithmetic[index].pop || (pair && second == 0)) {
            if (second != 0) {
                return false;
            }
            emit_stack_opcode(program, arithmetic[index].from_top, first);
        } else {
            if (pair && first != 0) {
                return false;
            }
            emit_stack_opcode(program, arithmetic[index].into_top, pair ? second : first);
        }
        return true;
    }
    return false;
}
#endif
