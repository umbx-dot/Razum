#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

enum { MAP_0F = 1, MAP_0F38 = 2, MAP_0F3A = 3, PREFIX_66 = 3 << 9, PREFIX_F2 = 1 << 9, PREFIX_F3 = 2 << 9 };

static bool vector_width(GeneratedOperand operand, int bytes) {
    return operand.kind == GENERATED_VECTOR && operand.width == (bytes == 32 ? 32 : 0);
}

static bool memory_width(GeneratedOperand operand, int bytes) {
    return operand.kind == GENERATED_MEMORY && (operand.width == 0 || operand.width == bytes);
}

static bool immediate_byte(GeneratedOperand operand, uint64_t maximum) {
    return operand.kind == GENERATED_IMMEDIATE && operand.immediate <= maximum;
}

static bool avx_two_operands(InternalProgram *program, const char *name, GeneratedOperand dest, GeneratedOperand source) {
    static const struct {
        const char *name;
        int load;
        int store;
    } moves[] = {
        {"vmovdqa", PREFIX_66 | 0x6f, PREFIX_66 | 0x7f},
        {"vmovdqu", PREFIX_F3 | 0x6f, PREFIX_F3 | 0x7f},
        {"vmovapd", PREFIX_66 | 0x28, PREFIX_66 | 0x29},
        {"vmovupd", PREFIX_66 | 0x10, PREFIX_66 | 0x11},
        {"vmovups", 0x10, 0x11},
    };
    if (strcmp(name, "vmovsd") == 0) {
        bool store = dest.kind == GENERATED_MEMORY;
        GeneratedOperand vector = store ? source : dest;
        GeneratedOperand other = store ? dest : source;
        if (!vector_width(vector, 16) || !memory_width(other, 8)) {
            return false;
        }
        other.width = 0;
        generated_modrm_avx(program, PREFIX_F2 | (store ? 0x11 : 0x10), vector.reg, other, 0, MAP_0F, false, -1);
        return true;
    }
    for (size_t index = 0; index < sizeof moves / sizeof *moves; index++) {
        if (strcmp(name, moves[index].name) == 0) {
            bool store = dest.kind == GENERATED_MEMORY || (dest.kind == GENERATED_VECTOR &&
                         source.kind == GENERATED_VECTOR && dest.reg < 8 && source.reg >= 8);
            GeneratedOperand vector = store ? source : dest;
            GeneratedOperand other = store ? dest : source;
            int width = vector.width == 32 ? 32 : 16;
            if (vector.kind != GENERATED_VECTOR || (!vector_width(other, width) && !memory_width(other, width))) {
                return false;
            }
            other.width = 0;
            generated_modrm_avx(program, store ? moves[index].store : moves[index].load, vector.reg, other, 0,
                                MAP_0F, width == 32, -1);
            return true;
        }
    }

    bool qword = strcmp(name, "vmovq") == 0;
    if (qword || strcmp(name, "vmovd") == 0) {
        bool to_vector = dest.kind == GENERATED_VECTOR;
        GeneratedOperand vector = to_vector ? dest : source;
        GeneratedOperand general = to_vector ? source : dest;
        if (!vector_width(vector, 16) || general.kind != GENERATED_REGISTER || general.width != (qword ? 8 : 4)) {
            return false;
        }
        generated_modrm_avx(program, PREFIX_66 | (to_vector ? 0x6e : 0x7e), vector.reg, general, 0, MAP_0F, false, -1);
        return true;
    }
    if (strcmp(name, "vmovmskpd") == 0 && dest.kind == GENERATED_REGISTER && dest.width == 4 && source.kind == GENERATED_VECTOR) {
        generated_modrm_avx(program, PREFIX_66 | 0x50, dest.reg, source, 0, MAP_0F, source.width == 32, -1);
        return true;
    }
    if (strcmp(name, "vpmovmskb") == 0 && dest.kind == GENERATED_REGISTER && dest.width == 4 && source.kind == GENERATED_VECTOR) {
        generated_modrm_avx(program, PREFIX_66 | 0xd7, dest.reg, source, 0, MAP_0F, source.width == 32, -1);
        return true;
    }
    if (dest.kind != GENERATED_VECTOR) {
        return false;
    }
    bool ymm = dest.width == 32;
    if (strcmp(name, "vsqrtpd") == 0 && (vector_width(source, ymm ? 32 : 16) || memory_width(source, ymm ? 32 : 16))) {
        source.width = 0;
        generated_modrm_avx(program, PREFIX_66 | 0x51, dest.reg, source, 0, MAP_0F, ymm, -1);
        return true;
    }
    if (strcmp(name, "vmovddup") == 0 && !ymm && (vector_width(source, 16) || memory_width(source, 8))) {
        source.width = 0;
        generated_modrm_avx(program, PREFIX_F2 | 0x12, dest.reg, source, 0, MAP_0F, false, -1);
        return true;
    }
    if (strcmp(name, "vbroadcasti128") == 0 && ymm && memory_width(source, 16)) {
        source.width = 0;
        generated_modrm_avx(program, PREFIX_66 | 0x5a, dest.reg, source, 0, MAP_0F38, true, -1);
        return true;
    }
    if (strcmp(name, "vcvtdq2pd") == 0 && (vector_width(source, 16) || memory_width(source, ymm ? 16 : 8))) {
        source.width = 0;
        generated_modrm_avx(program, PREFIX_F3 | 0xe6, dest.reg, source, 0, MAP_0F, ymm, -1);
        return true;
    }
    static const struct {
        const char *name;
        int opcode;
        int width;
    } broadcasts[] = {{"vbroadcastsd", 0x19, 8}, {"vpbroadcastb", 0x78, 1}, {"vpbroadcastd", 0x58, 4}, {"vpbroadcastq", 0x59, 8}};
    for (size_t index = 0; index < sizeof broadcasts / sizeof *broadcasts; index++) {
        if (strcmp(name, broadcasts[index].name) == 0 && (ymm || broadcasts[index].opcode != 0x19) &&
            (vector_width(source, 16) || memory_width(source, broadcasts[index].width))) {
            source.width = 0;
            generated_modrm_avx(program, PREFIX_66 | broadcasts[index].opcode, dest.reg, source, 0, MAP_0F38, ymm, -1);
            return true;
        }
    }
    return false;
}

bool generated_avx(InternalProgram *program, const char *name, GeneratedOperand dest, GeneratedOperand left, GeneratedOperand right,
                   GeneratedOperand immediate) {
    if (right.kind == GENERATED_INVALID) {
        return avx_two_operands(program, name, dest, left);
    }
    if (dest.kind != GENERATED_VECTOR) {
        return false;
    }
    bool ymm = dest.width == 32;
    int width = ymm ? 32 : 16;
    if (right.kind == GENERATED_IMMEDIATE) {
        if (!immediate_byte(right, UINT8_MAX)) {
            return false;
        }
        int literal = (int)right.immediate;
        if ((strcmp(name, "vextracti128") == 0 || strcmp(name, "vextractf128") == 0) &&
            !ymm && vector_width(left, 32) && literal <= 1) {
            int opcode = name[8] == 'f' ? 0x19 : 0x39;
            generated_modrm_avx(program, PREFIX_66 | opcode, left.reg, dest, 0, MAP_0F3A, true, literal);
            return true;
        }
        bool shift_left = strcmp(name, "vpsllq") == 0;
        if ((shift_left || strcmp(name, "vpsrlq") == 0) && vector_width(left, width)) {
            generated_modrm_avx(program, PREFIX_66 | 0x73, shift_left ? 6 : 2, left, dest.reg, MAP_0F, ymm, literal);
            return true;
        }
        bool byte_shift_left = strcmp(name, "vpslldq") == 0;
        if ((byte_shift_left || strcmp(name, "vpsrldq") == 0) && vector_width(left, width)) {
            generated_modrm_avx(program, PREFIX_66 | 0x73, byte_shift_left ? 7 : 3, left, dest.reg, MAP_0F, ymm, literal);
            return true;
        }
        if (strcmp(name, "vpshufd") == 0 && (vector_width(left, width) || memory_width(left, width))) {
            left.width = 0;
            generated_modrm_avx(program, PREFIX_66 | 0x70, dest.reg, left, 0, MAP_0F, ymm, literal);
            return true;
        }
        return false;
    }
    if (!vector_width(left, width)) {
        return false;
    }
    if (immediate.kind != GENERATED_INVALID) {
        if ((strcmp(name, "vinsertf128") == 0 || strcmp(name, "vinserti128") == 0) && ymm && immediate_byte(immediate, 1) &&
            (vector_width(right, 16) || memory_width(right, 16))) {
            right.width = 0;
            int opcode = name[7] == 'f' ? 0x18 : 0x38;
            generated_modrm_avx(program, PREFIX_66 | opcode, dest.reg, right, left.reg, MAP_0F3A, true, (int)immediate.immediate);
            return true;
        }
        if (strcmp(name, "vpclmulqdq") == 0 && immediate_byte(immediate, UINT8_MAX) &&
            (vector_width(right, width) || memory_width(right, width))) {
            right.width = 0;
            generated_modrm_avx(program, PREFIX_66 | 0x44, dest.reg, right, left.reg, MAP_0F3A, ymm, (int)immediate.immediate);
            return true;
        }
        if (strcmp(name, "vcmppd") != 0 || !immediate_byte(immediate, 31) ||
            (!vector_width(right, width) && !memory_width(right, width))) {
            return false;
        }
        right.width = 0;
        generated_modrm_avx(program, PREFIX_66 | 0xc2, dest.reg, right, left.reg, MAP_0F, ymm, (int)immediate.immediate);
        return true;
    }
    if (strcmp(name, "vcvtsi2sd") == 0 && !ymm && right.kind == GENERATED_REGISTER && (right.width == 4 || right.width == 8)) {
        generated_modrm_avx(program, PREFIX_F2 | 0x2a, dest.reg, right, left.reg, MAP_0F, false, -1);
        return true;
    }
    if ((strcmp(name, "vfmadd231pd") == 0 || strcmp(name, "vfnmadd231pd") == 0) &&
        (vector_width(right, width) || memory_width(right, width))) {
        right.width = 8;
        int opcode = name[2] == 'n' ? 0xbc : 0xb8;
        generated_modrm_avx(program, PREFIX_66 | opcode, dest.reg, right, left.reg, MAP_0F38, ymm, -1);
        return true;
    }
    if ((strcmp(name, "vfmadd231sd") == 0 || strcmp(name, "vfnmadd231sd") == 0) && !ymm &&
        (vector_width(right, 16) || memory_width(right, 8))) {
        right.width = 8;
        int opcode = name[2] == 'n' ? 0xbd : 0xb9;
        generated_modrm_avx(program, PREFIX_66 | opcode, dest.reg, right, left.reg, MAP_0F38, false, -1);
        return true;
    }
    static const struct {
        const char *name;
        int opcode;
        int map;
        int scalar_width;
    } operations[] = {
        {"vaddsd", PREFIX_F2 | 0x58, MAP_0F, 8}, {"vsubsd", PREFIX_F2 | 0x5c, MAP_0F, 8},
        {"vmulsd", PREFIX_F2 | 0x59, MAP_0F, 8}, {"vdivsd", PREFIX_F2 | 0x5e, MAP_0F, 8},
        {"vaddss", PREFIX_F3 | 0x58, MAP_0F, 4}, {"vsubss", PREFIX_F3 | 0x5c, MAP_0F, 4},
        {"vmulss", PREFIX_F3 | 0x59, MAP_0F, 4}, {"vdivss", PREFIX_F3 | 0x5e, MAP_0F, 4},
        {"vaddpd", PREFIX_66 | 0x58, MAP_0F, 0}, {"vsubpd", PREFIX_66 | 0x5c, MAP_0F, 0},
        {"vmulpd", PREFIX_66 | 0x59, MAP_0F, 0}, {"vdivpd", PREFIX_66 | 0x5e, MAP_0F, 0},
        {"vunpcklpd", PREFIX_66 | 0x14, MAP_0F, 0}, {"vunpckhpd", PREFIX_66 | 0x15, MAP_0F, 0},
        {"vmovhpd", PREFIX_66 | 0x16, MAP_0F, 8},
        {"vandpd", PREFIX_66 | 0x54, MAP_0F, 0}, {"vxorpd", PREFIX_66 | 0x57, MAP_0F, 0},
        {"vpaddb", PREFIX_66 | 0xfc, MAP_0F, 0}, {"vpand", PREFIX_66 | 0xdb, MAP_0F, 0},
        {"vpaddd", PREFIX_66 | 0xfe, MAP_0F, 0}, {"vpaddq", PREFIX_66 | 0xd4, MAP_0F, 0},
        {"vpsubd", PREFIX_66 | 0xfa, MAP_0F, 0}, {"vpsubq", PREFIX_66 | 0xfb, MAP_0F, 0},
        {"vpcmpeqb", PREFIX_66 | 0x74, MAP_0F, 0}, {"vpcmpeqd", PREFIX_66 | 0x76, MAP_0F, 0},
        {"vpsadbw", PREFIX_66 | 0xf6, MAP_0F, 0}, {"vpxor", PREFIX_66 | 0xef, MAP_0F, 0},
        {"vpor", PREFIX_66 | 0xeb, MAP_0F, 0}, {"vpshufb", PREFIX_66 | 0x00, MAP_0F38, 0},
        {"vaesenc", PREFIX_66 | 0xdc, MAP_0F38, 0}, {"vaesenclast", PREFIX_66 | 0xdd, MAP_0F38, 0},
        {"vpmuludq", PREFIX_66 | 0xf4, MAP_0F, 0}, {"vpmulld", PREFIX_66 | 0x40, MAP_0F38, 0},
    };
    for (size_t index = 0; index < sizeof operations / sizeof *operations; index++) {
        if (strcmp(name, operations[index].name) == 0) {
            int scalar = operations[index].scalar_width;
            if ((scalar != 0 && ymm) || (!vector_width(right, width) && !memory_width(right, scalar != 0 ? scalar : width))) {
                return false;
            }
            right.width = 0;
            generated_modrm_avx(program, operations[index].opcode, dest.reg, right, left.reg, operations[index].map, ymm, -1);
            return true;
        }
    }
    return false;
}
#endif
