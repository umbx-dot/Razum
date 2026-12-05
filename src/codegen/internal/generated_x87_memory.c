#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_x87_memory(InternalProgram *program, const char *name, GeneratedOperand operand) {
    enum { UNSIZED, WORD, DWORD, QWORD, TWORD, BYTE };
    static const struct {
        const char *name;
        unsigned encoding[6];
        bool wait;
    } forms[] = {
        {"fld",    {0xd900, 0, 0xd900, 0xdd00, 0xdb05}, false},
        {"fst",    {0xd902, 0, 0xd902, 0xdd02}, false},
        {"fstp",   {0xd903, 0, 0xd903, 0xdd03, 0xdb07}, false},
        {"fild",   {0xdb00, 0xdf00, 0xdb00, 0xdf05}, false},
        {"fist",   {0xdb02, 0xdf02, 0xdb02}, false},
        {"fistp",  {0xdb03, 0xdf03, 0xdb03, 0xdf07}, false},
        {"fisttp", {0xdf01, 0xdf01, 0xdb01, 0xdd01}, false},
        {"fbld",   {0xdf04, 0xdf04, 0xdf04, 0xdf04, 0xdf04, 0xdf04}, false},
        {"fbstp",  {0xdf06, 0xdf06, 0xdf06, 0xdf06, 0xdf06, 0xdf06}, false},
        {"fadd",   {0xd800, 0, 0xd800, 0xdc00}, false},
        {"fmul",   {0xd801, 0, 0xd801, 0xdc01}, false},
        {"fcom",   {0xd802, 0, 0xd802, 0xdc02}, false},
        {"fcomp",  {0xd803, 0, 0xd803, 0xdc03}, false},
        {"fsub",   {0xd804, 0, 0xd804, 0xdc04}, false},
        {"fsubr",  {0xd805, 0, 0xd805, 0xdc05}, false},
        {"fdiv",   {0xd806, 0, 0xd806, 0xdc06}, false},
        {"fdivr",  {0xd807, 0, 0xd807, 0xdc07}, false},
        {"fiadd",  {0xda00, 0xde00, 0xda00}, false},
        {"fimul",  {0xda01, 0xde01, 0xda01}, false},
        {"ficom",  {0xda02, 0xde02, 0xda02}, false},
        {"ficomp", {0xda03, 0xde03, 0xda03}, false},
        {"fisub",  {0xda04, 0xde04, 0xda04}, false},
        {"fisubr", {0xda05, 0xde05, 0xda05}, false},
        {"fidiv",  {0xda06, 0xde06, 0xda06}, false},
        {"fidivr", {0xda07, 0xde07, 0xda07}, false},
        {"fldcw",  {0xd905, 0xd905, 0xd905, 0xd905, 0xd905, 0xd905}, false},
        {"fnstcw", {0xd907, 0xd907, 0xd907, 0xd907, 0xd907, 0xd907}, false}, {"fstcw", {0xd907, 0xd907, 0xd907, 0xd907, 0xd907, 0xd907}, true},
        {"fnstsw", {0xdd07, 0xdd07, 0xdd07, 0xdd07, 0xdd07, 0xdd07}, false}, {"fstsw", {0xdd07, 0xdd07, 0xdd07, 0xdd07, 0xdd07, 0xdd07}, true},
        {"fldenv", {0xd904, 0xd904, 0xd904, 0xd904, 0xd904, 0xd904}, false},
        {"fnstenv",{0xd906, 0xd906, 0xd906, 0xd906, 0xd906, 0xd906}, false}, {"fstenv", {0xd906, 0xd906, 0xd906, 0xd906, 0xd906, 0xd906}, true},
        {"frstor", {0xdd04, 0xdd04, 0xdd04, 0xdd04, 0xdd04, 0xdd04}, false},
        {"fnsave", {0xdd06, 0xdd06, 0xdd06, 0xdd06, 0xdd06, 0xdd06}, false}, {"fsave", {0xdd06, 0xdd06, 0xdd06, 0xdd06, 0xdd06, 0xdd06}, true}
    };
    int size;
    switch (operand.width) {
        case 0: size = UNSIZED; break;
        case 1: size = BYTE; break;
        case 2: size = WORD; break;
        case 4: size = DWORD; break;
        case 8: size = QWORD; break;
        case 10: size = TWORD; break;
        default: return false;
    }
    for (size_t index = 0; index < sizeof forms / sizeof *forms; index++) {
        if (strcmp(name, forms[index].name) != 0) {
            continue;
        }
        unsigned encoding = forms[index].encoding[size];
        if (encoding == 0) {
            return false;
        }
        if (forms[index].wait) {
            internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x9b, 0);
        }
        operand.width = 0;
        generated_modrm(program, (int)(encoding >> 8), (int)(encoding & 7), operand, 0, 0);
        return true;
    }
    return false;
}
#endif
