#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

typedef enum { BMI2_REGISTER_SECOND, BMI2_REGISTER_THIRD, BMI2_IMMEDIATE_THIRD } Bmi2Operands;

bool generated_bmi2(InternalProgram *program, const char *name, GeneratedOperand destination,
                    GeneratedOperand middle, GeneratedOperand last) {
    enum { PREFIX_F2 = 1 << 9, PREFIX_F3 = 2 << 9, PREFIX_66 = 3 << 9, MAP_0F38 = 2, MAP_0F3A = 3 };
    static const struct {
        const char *name;
        int opcode;
        Bmi2Operands operands;
    } operations[] = {
        {"pdep", PREFIX_F2 | 0xf5, BMI2_REGISTER_SECOND}, {"pext", PREFIX_F3 | 0xf5, BMI2_REGISTER_SECOND},
        {"mulx", PREFIX_F2 | 0xf6, BMI2_REGISTER_SECOND}, {"bzhi", 0xf5, BMI2_REGISTER_THIRD},
        {"shlx", PREFIX_66 | 0xf7, BMI2_REGISTER_THIRD}, {"shrx", PREFIX_F2 | 0xf7, BMI2_REGISTER_THIRD},
        {"sarx", PREFIX_F3 | 0xf7, BMI2_REGISTER_THIRD}, {"rorx", PREFIX_F2 | 0xf0, BMI2_IMMEDIATE_THIRD},
    };
    if (destination.kind != GENERATED_REGISTER || destination.width < 4) {
        return false;
    }
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(name, operations[index].name) != 0) {
            continue;
        }
        Bmi2Operands operands = operations[index].operands;
        bool register_second = operands == BMI2_REGISTER_SECOND;
        GeneratedOperand rm = register_second ? last : middle;
        GeneratedOperand extra = register_second ? middle : last;
        if ((rm.kind != GENERATED_REGISTER && rm.kind != GENERATED_MEMORY) ||
            (rm.width != 0 && rm.width != destination.width)) {
            return false;
        }
        rm.width = destination.width;
        if (operands == BMI2_IMMEDIATE_THIRD) {
            if (extra.kind != GENERATED_IMMEDIATE || (extra.immediate > UINT8_MAX && extra.immediate < UINT64_MAX - INT8_MAX)) {
                return false;
            }
            generated_modrm_avx(program, operations[index].opcode, destination.reg, rm, 0, MAP_0F3A, false, (uint8_t)extra.immediate);
        } else {
            if (extra.kind != GENERATED_REGISTER || extra.width != destination.width) {
                return false;
            }
            generated_modrm_avx(program, operations[index].opcode, destination.reg, rm, extra.reg, MAP_0F38, false, -1);
        }
        return true;
    }
    return false;
}
#endif
