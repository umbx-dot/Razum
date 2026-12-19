#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

static void emit_li(InternalProgram *program, unsigned rd, int64_t value) {
    int32_t low = (int32_t)(value & 0xfff);
    if (low >= 2048) {
        low -= 4096;
    }
    if (value == (int64_t)low) {
        riscv64_asm_word(program, UINT32_C(0x00000013) | (rd << 7) | (((uint32_t)low & UINT32_C(0xfff)) << 20));
        return;
    }
    uint64_t uval = (uint64_t)value;
    uint64_t shifted = (uval >> 12) | ((uval >> 63) != 0 ? UINT64_C(0xfff0000000000000) : UINT64_C(0));
    int64_t upper = (int64_t)shifted + (low < 0 ? 1 : 0);
    if ((int64_t)(int32_t)value == value) {
        riscv64_asm_word(program, UINT32_C(0x00000037) | (rd << 7) | (((uint32_t)upper & UINT32_C(0xfffff)) << 12));
        if (low != 0) {
            riscv64_asm_word(program, UINT32_C(0x0000001b) | (rd << 7) | (rd << 15) | (((uint32_t)low & UINT32_C(0xfff)) << 20));
        }
        return;
    }
    int shift = 12;
    while ((upper & 0xfff) == 0 && shift <= 48) {
        uint64_t uupper = (uint64_t)upper;
        upper = (int64_t)((uupper >> 12) | ((uupper >> 63) != 0 ? UINT64_C(0xfff0000000000000) : UINT64_C(0)));
        shift += 12;
    }
    emit_li(program, rd, upper);
    riscv64_asm_word(program, UINT32_C(0x00001013) | (rd << 7) | (rd << 15) | (((uint32_t)shift & 63U) << 20));
    if (low != 0) {
        riscv64_asm_word(program, UINT32_C(0x00000013) | (rd << 7) | (rd << 15) | (((uint32_t)low & UINT32_C(0xfff)) << 20));
    }
}

static bool emit_reg_op(InternalProgram *program, const Riscv64AsmInstruction *instruction, uint32_t base) {
    Riscv64AsmRegister rd;
    Riscv64AsmRegister rs1;
    Riscv64AsmRegister rs2;
    if (instruction->count != 3 ||
        !riscv64_asm_register(instruction->operands[0], &rd) || rd.floating ||
        !riscv64_asm_register(instruction->operands[1], &rs1) || rs1.floating ||
        !riscv64_asm_register(instruction->operands[2], &rs2) || rs2.floating) {
        return false;
    }
    riscv64_asm_word(program, base | (rd.number << 7) | (rs1.number << 15) | (rs2.number << 20));
    return true;
}

static bool emit_imm_op(InternalProgram *program, const Riscv64AsmInstruction *instruction, uint32_t base, bool shift) {
    Riscv64AsmRegister rd;
    Riscv64AsmRegister rs1;
    int64_t value = 0;
    if (instruction->count != 3 ||
        !riscv64_asm_register(instruction->operands[0], &rd) || rd.floating ||
        !riscv64_asm_register(instruction->operands[1], &rs1) || rs1.floating ||
        !riscv64_asm_immediate(instruction->operands[2], &value, NULL, NULL)) {
        return false;
    }
    if (shift) {
        if (value < 0 || value > 63) {
            return false;
        }
        riscv64_asm_word(program, base | (rd.number << 7) | (rs1.number << 15) | ((uint32_t)value << 20));
        return true;
    }
    if (value < -2048 || value > 2047) {
        return false;
    }
    riscv64_asm_word(program, base | (rd.number << 7) | (rs1.number << 15) | (((uint32_t)value & UINT32_C(0xfff)) << 20));
    return true;
}

bool riscv64_asm_instruction(InternalProgram *program, const Riscv64AsmInstruction *instruction) {
    const char *name = instruction->name;
    int count = instruction->count;
    if (strcmp(name, "nop") == 0 && count == 0) {
        riscv64_asm_word(program, UINT32_C(0x00000013));
        return true;
    }
    if (strcmp(name, "ret") == 0 && count == 0) {
        riscv64_asm_word(program, UINT32_C(0x00008067));
        return true;
    }
    if ((strcmp(name, ".word") == 0 || strcmp(name, ".inst") == 0) && count == 1) {
        uint64_t value = 0;
        bool negative = false;
        if (!riscv64_asm_immediate(instruction->operands[0], NULL, &value, &negative) || negative || value > UINT32_MAX) {
            return false;
        }
        riscv64_asm_word(program, (uint32_t)value);
        return true;
    }
    if (strcmp(name, "frcsr") == 0 && count == 1) {
        Riscv64AsmRegister rd;
        if (!riscv64_asm_register(instruction->operands[0], &rd) || rd.floating) {
            return false;
        }
        riscv64_asm_word(program, UINT32_C(0x00302073) | (rd.number << 7));
        return true;
    }
    if (strcmp(name, "fscsr") == 0 && (count == 1 || count == 2)) {
        Riscv64AsmRegister rd = {0, false};
        Riscv64AsmRegister rs;
        if (count == 2 && (!riscv64_asm_register(instruction->operands[0], &rd) || rd.floating)) {
            return false;
        }
        if (!riscv64_asm_register(instruction->operands[count - 1], &rs) || rs.floating) {
            return false;
        }
        riscv64_asm_word(program, UINT32_C(0x00301073) | (rd.number << 7) | (rs.number << 15));
        return true;
    }
    if (strcmp(name, "lw") == 0 || strcmp(name, "ld") == 0 || strcmp(name, "sw") == 0 || strcmp(name, "sd") == 0) {
        Riscv64AsmRegister reg;
        uint32_t word = 0;
        if (count != 2 || !riscv64_asm_register(instruction->operands[0], &reg) ||
            !riscv64_asm_memory(program, instruction->operands[1], reg, name[0] == 'l', name[1] == 'd', &word)) {
            return false;
        }
        riscv64_asm_word(program, word);
        return true;
    }
    if (strcmp(name, "li") == 0 && count == 2) {
        Riscv64AsmRegister rd;
        int64_t value = 0;
        if (!riscv64_asm_register(instruction->operands[0], &rd) || rd.floating ||
            !riscv64_asm_immediate(instruction->operands[1], &value, NULL, NULL)) {
            return false;
        }
        emit_li(program, rd.number, value);
        return true;
    }
    if (strcmp(name, "mv") == 0 && count == 2) {
        Riscv64AsmRegister rd;
        Riscv64AsmRegister rs;
        if (!riscv64_asm_register(instruction->operands[0], &rd) || rd.floating ||
            !riscv64_asm_register(instruction->operands[1], &rs) || rs.floating) {
            return false;
        }
        riscv64_asm_word(program, UINT32_C(0x00000013) | (rd.number << 7) | (rs.number << 15));
        return true;
    }
    if (strcmp(name, "fmv.d.x") == 0 && count == 2) {
        Riscv64AsmRegister fd;
        Riscv64AsmRegister rs;
        if (!riscv64_asm_register(instruction->operands[0], &fd) || !fd.floating ||
            !riscv64_asm_register(instruction->operands[1], &rs) || rs.floating) {
            return false;
        }
        riscv64_asm_word(program, UINT32_C(0xf2000053) | (fd.number << 7) | (rs.number << 15));
        return true;
    }
    if (strcmp(name, "fmv.x.d") == 0 && count == 2) {
        Riscv64AsmRegister rd;
        Riscv64AsmRegister fs;
        if (!riscv64_asm_register(instruction->operands[0], &rd) || rd.floating ||
            !riscv64_asm_register(instruction->operands[1], &fs) || !fs.floating) {
            return false;
        }
        riscv64_asm_word(program, UINT32_C(0xe2000053) | (rd.number << 7) | (fs.number << 15));
        return true;
    }
    if (strcmp(name, "slli") == 0) {
        return emit_imm_op(program, instruction, UINT32_C(0x00001013), true);
    }
    if (strcmp(name, "srli") == 0) {
        return emit_imm_op(program, instruction, UINT32_C(0x00005013), true);
    }
    if (strcmp(name, "srai") == 0) {
        return emit_imm_op(program, instruction, UINT32_C(0x40005013), true);
    }
    if (strcmp(name, "addi") == 0) {
        return emit_imm_op(program, instruction, UINT32_C(0x00000013), false);
    }
    if (strcmp(name, "addiw") == 0) {
        return emit_imm_op(program, instruction, UINT32_C(0x0000001b), false);
    }
    if (strcmp(name, "add") == 0) {
        return emit_reg_op(program, instruction, UINT32_C(0x00000033));
    }
    if (strcmp(name, "addw") == 0) {
        return emit_reg_op(program, instruction, UINT32_C(0x0000003b));
    }
    if (strcmp(name, "sub") == 0) {
        return emit_reg_op(program, instruction, UINT32_C(0x40000033));
    }
    if (strcmp(name, "subw") == 0) {
        return emit_reg_op(program, instruction, UINT32_C(0x4000003b));
    }
    return false;
}
#endif
