#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_x87(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right) {
    if (left.kind == GENERATED_MEMORY && right.kind == GENERATED_INVALID) {
        return generated_x87_memory(program, name, left);
    }
    if (left.kind == GENERATED_INVALID && right.kind == GENERATED_INVALID) {
        static const struct {
            const char *name;
            unsigned encoding;
            bool wait;
        } operations[] = {
            {"fninit", 0xe3db, false}, {"finit", 0xe3db, true},
            {"fnclex", 0xe2db, false}, {"fclex", 0xe2db, true}, {"fnop", 0xd0d9, false},
            {"fneni", 0xe0db, false}, {"feni", 0xe0db, true}, {"fndisi", 0xe1db, false}, {"fdisi", 0xe1db, true},
            {"fsetpm", 0xe4db, false}, {"fchs", 0xe0d9, false}, {"fabs", 0xe1d9, false},
            {"ftst", 0xe4d9, false}, {"fxam", 0xe5d9, false}, {"fld1", 0xe8d9, false},
            {"fldl2t", 0xe9d9, false}, {"fldl2e", 0xead9, false}, {"fldpi", 0xebd9, false},
            {"fldlg2", 0xecd9, false}, {"fldln2", 0xedd9, false}, {"fldz", 0xeed9, false},
            {"f2xm1", 0xf0d9, false}, {"fyl2x", 0xf1d9, false}, {"fptan", 0xf2d9, false},
            {"fpatan", 0xf3d9, false}, {"fxtract", 0xf4d9, false}, {"fprem1", 0xf5d9, false},
            {"fdecstp", 0xf6d9, false}, {"fincstp", 0xf7d9, false}, {"fprem", 0xf8d9, false},
            {"fyl2xp1", 0xf9d9, false}, {"fsqrt", 0xfad9, false}, {"fsincos", 0xfbd9, false},
            {"frndint", 0xfcd9, false}, {"fscale", 0xfdd9, false}, {"fsin", 0xfed9, false}, {"fcos", 0xffd9, false},
            {"fcompp", 0xd9de, false}, {"fucompp", 0xe9da, false}
        };
        for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
            if (strcmp(operations[index].name, name) == 0) {
                if (operations[index].wait) {
                    internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x9b, 0);
                }
                internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, operations[index].encoding, 0);
                return true;
            }
        }
    }
    return generated_x87_stack(program, name, left, right);
}
#endif
