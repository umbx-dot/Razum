#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_sse(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right, GeneratedOperand last) {
    const int packed = 0x100 | (3 << 9);
    if (last.kind != GENERATED_INVALID) {
        if (strcmp(name, "sha256rnds2") == 0 && left.kind == GENERATED_VECTOR &&
            (right.kind == GENERATED_VECTOR || right.kind == GENERATED_MEMORY) &&
            (right.width == 0 || right.width == 16) && last.kind == GENERATED_VECTOR && last.reg == 0) {
            right.width = 0;
            generated_modrm_sse_map(program, 0x100 | 0xcb, left.reg, right, 2, -1);
            return true;
        }
        bool shuffle = strcmp(name, "pshufd") == 0;
        bool shufps = strcmp(name, "shufps") == 0;
        bool carryless = strcmp(name, "pclmulqdq") == 0;
        bool alignr = strcmp(name, "palignr") == 0;
        bool keygen = strcmp(name, "aeskeygenassist") == 0;
        int maximum = shuffle || shufps || carryless || alignr || keygen ? UINT8_MAX : 7;
        if ((!shuffle && !shufps && !carryless && !alignr && !keygen && strcmp(name, "cmppd") != 0) ||
            left.kind != GENERATED_VECTOR || (right.kind != GENERATED_VECTOR && right.kind != GENERATED_MEMORY) ||
            (right.width != 0 && right.width != 16) || last.kind != GENERATED_IMMEDIATE ||
            last.immediate > (uint64_t)maximum) {
            return false;
        }
        right.width = 0;
        if (carryless || alignr || keygen) {
            int opcode = carryless ? 0x44 : alignr ? 0x0f : 0xdf;
            generated_modrm_sse_map(program, packed | opcode, left.reg, right, 3, (uint8_t)last.immediate);
        } else if (shufps) {
            generated_modrm(program, 0x100 | 0xc6, left.reg, right, 1, (uint8_t)last.immediate);
        } else {
            generated_modrm(program, packed | (shuffle ? 0x70 : 0xc2), left.reg, right, 1, (uint8_t)last.immediate);
        }
        return true;
    }
    if (left.kind == GENERATED_VECTOR && right.kind == GENERATED_IMMEDIATE && right.immediate <= UINT8_MAX) {
        static const struct {
            const char *name;
            int opcode;
            int group;
        } shifts[] = {
            {"psllw", 0x71, 6}, {"psrlw", 0x71, 2}, {"psllq", 0x73, 6}, {"psrlq", 0x73, 2},
            {"pslldq", 0x73, 7}, {"psrldq", 0x73, 3},
        };
        for (size_t index = 0; index < sizeof shifts / sizeof *shifts; index++) {
            if (strcmp(name, shifts[index].name) == 0) {
                generated_modrm(program, packed | shifts[index].opcode, shifts[index].group, left, 1, (uint8_t)right.immediate);
                return true;
            }
        }
    }
    if (strcmp(name, "cmpunordpd") == 0 && left.kind == GENERATED_VECTOR && right.kind == GENERATED_VECTOR) {
        generated_modrm(program, packed | 0xc2, left.reg, right, 1, 3);
        return true;
    }
    bool byte_mask = strcmp(name, "pmovmskb") == 0;
    if ((byte_mask || strcmp(name, "movmskpd") == 0) && left.kind == GENERATED_REGISTER && left.width == 4 &&
        right.kind == GENERATED_VECTOR) {
        generated_modrm(program, packed | (byte_mask ? 0xd7 : 0x50), left.reg, right, 0, 0);
        return true;
    }
    if (left.kind == GENERATED_VECTOR && (right.kind == GENERATED_VECTOR || right.kind == GENERATED_MEMORY) &&
        (right.width == 0 || right.width == 16)) {
        int sha_opcode = strcmp(name, "sha256rnds2") == 0 ? 0xcb : strcmp(name, "sha256msg1") == 0 ? 0xcc :
                         strcmp(name, "sha256msg2") == 0 ? 0xcd : -1;
        if (sha_opcode >= 0) {
            right.width = 0;
            generated_modrm_sse_map(program, 0x100 | sha_opcode, left.reg, right, 2, -1);
            return true;
        }
        int opcode = strcmp(name, "pshufb") == 0 ? 0x00 : strcmp(name, "aesenc") == 0 ? 0xdc :
                     strcmp(name, "aesenclast") == 0 ? 0xdd : -1;
        if (opcode >= 0) {
            right.width = 0;
            generated_modrm_sse_map(program, packed | opcode, left.reg, right, 2, -1);
            return true;
        }
    }
    static const struct {
        const char *name;
        int opcode;
        int prefix;
        int width;
        int store;
    } operations[] = {
        {"movsd", 0x10, 1, 8, 0x11}, {"movss", 0x10, 2, 4, 0x11},
        {"movaps", 0x28, 0, 16, 0x29}, {"movapd", 0x28, 3, 16, 0x29}, {"movups", 0x10, 0, 16, 0x11}, {"movupd", 0x10, 3, 16, 0x11},
        {"addsd", 0x58, 1, 8, 0}, {"addss", 0x58, 2, 4, 0}, {"subsd", 0x5c, 1, 8, 0}, {"subss", 0x5c, 2, 4, 0},
        {"mulsd", 0x59, 1, 8, 0}, {"mulss", 0x59, 2, 4, 0}, {"divsd", 0x5e, 1, 8, 0}, {"divss", 0x5e, 2, 4, 0},
        {"ucomisd", 0x2e, 3, 8, 0}, {"ucomiss", 0x2e, 0, 4, 0},
        {"comisd", 0x2f, 3, 8, 0}, {"comiss", 0x2f, 0, 4, 0},
        {"sqrtsd", 0x51, 1, 8, 0}, {"sqrtss", 0x51, 2, 4, 0},
        {"xorpd", 0x57, 3, 16, 0}, {"xorps", 0x57, 0, 16, 0},
        {"cvtsd2ss", 0x5a, 1, 8, 0}, {"cvtss2sd", 0x5a, 2, 4, 0},
        {"movdqa", 0x6f, 3, 16, 0x7f}, {"movdqu", 0x6f, 2, 16, 0x7f},
        {"paddd", 0xfe, 3, 16, 0}, {"paddq", 0xd4, 3, 16, 0}, {"psubd", 0xfa, 3, 16, 0}, {"psubq", 0xfb, 3, 16, 0},
        {"pmuludq", 0xf4, 3, 16, 0}, {"psadbw", 0xf6, 3, 16, 0}, {"pxor", 0xef, 3, 16, 0}, {"por", 0xeb, 3, 16, 0}, {"pand", 0xdb, 3, 16, 0},
        {"pcmpgtb", 0x64, 3, 16, 0}, {"pcmpeqb", 0x74, 3, 16, 0}, {"pcmpeqd", 0x76, 3, 16, 0},
        {"punpcklbw", 0x60, 3, 16, 0}, {"punpcklwd", 0x61, 3, 16, 0}, {"punpckldq", 0x62, 3, 16, 0}, {"punpcklqdq", 0x6c, 3, 16, 0}, {"unpcklpd", 0x14, 3, 16, 0}, {"unpckhpd", 0x15, 3, 16, 0},
        {"movhpd", 0x16, 3, 8, 0x17}, {"sqrtpd", 0x51, 3, 16, 0},
        {"addpd", 0x58, 3, 16, 0}, {"subpd", 0x5c, 3, 16, 0}, {"mulpd", 0x59, 3, 16, 0}, {"divpd", 0x5e, 3, 16, 0},
        {"andpd", 0x54, 3, 16, 0}, {"cvtdq2pd", 0xe6, 2, 8, 0},
    };
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(name, operations[index].name) == 0) {
            bool store = left.kind == GENERATED_MEMORY;
            GeneratedOperand vector = store ? right : left;
            GeneratedOperand operand = store ? left : right;
            int opcode = store ? operations[index].store : operations[index].opcode;
            if (opcode == 0 || vector.kind != GENERATED_VECTOR ||
                (operand.kind != GENERATED_VECTOR && operand.kind != GENERATED_MEMORY) ||
                (operand.width != 0 && operand.width != operations[index].width)) {
                return false;
            }
            operand.width = 0;
            generated_modrm(program, opcode | 0x100 | (operations[index].prefix << 9), vector.reg, operand, 0, 0);
            return true;
        }
    }
    if (strcmp(name, "cvtsi2sd") == 0 && left.kind == GENERATED_VECTOR &&
        right.kind == GENERATED_REGISTER && right.width >= 4) {
        generated_modrm(program, 0x12a | (1 << 9), left.reg, right, 0, 0);
        return true;
    }
    if (strcmp(name, "cvttsd2si") == 0 && left.kind == GENERATED_REGISTER && left.width >= 4 &&
        right.kind == GENERATED_VECTOR) {
        right.width = left.width;
        generated_modrm(program, 0x12c | (1 << 9), left.reg, right, 0, 0);
        return true;
    }
    bool wide = strcmp(name, "movq") == 0;
    if (wide && left.kind == GENERATED_VECTOR && right.kind == GENERATED_MEMORY &&
        (right.width == 0 || right.width == 8)) {
        right.width = 0;
        generated_modrm(program, 0x17e | (2 << 9), left.reg, right, 0, 0);
        return true;
    }
    if (wide && left.kind == GENERATED_MEMORY && right.kind == GENERATED_VECTOR &&
        (left.width == 0 || left.width == 8)) {
        left.width = 0;
        generated_modrm(program, 0x1d6 | (3 << 9), right.reg, left, 0, 0);
        return true;
    }
    if (wide || strcmp(name, "movd") == 0) {
        bool to_vector = left.kind == GENERATED_VECTOR;
        GeneratedOperand vector = to_vector ? left : right;
        GeneratedOperand operand = to_vector ? right : left;
        if (vector.kind == GENERATED_VECTOR && operand.kind == GENERATED_REGISTER && operand.width == (wide ? 8 : 4)) {
            generated_modrm(program, (to_vector ? 0x16e : 0x17e) | (3 << 9), vector.reg, operand, 0, 0);
            return true;
        }
    }
    return false;
}
#endif
