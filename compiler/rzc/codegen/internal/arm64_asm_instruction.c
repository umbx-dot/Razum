#include "codegen/internal/arm64_assembly.h"

#ifdef RAZUM_ARM64_ENCODER
#include <string.h>

#include "codegen/internal/generated_assembly.h"

static bool general(Arm64AsmRegister reg) {
    return reg.kind == 'x' || reg.kind == 'w';
}

static bool move_integer(InternalProgram *program, const Arm64AsmInstruction *instruction, Arm64AsmRegister target) {
    Arm64AsmRegister source;
    uint32_t width = target.kind == 'x' ? UINT32_C(0x80000000) : 0;
    if (arm64_asm_register(instruction->operands[1], &source)) {
        if (source.kind != target.kind) {
            return false;
        }
        bool stack = target.stack || source.stack;
        if (stack && ((target.number == 31 && !target.stack) || (source.number == 31 && !source.stack))) {
            return false;
        }
        uint32_t operation = stack ? UINT32_C(0x11000000) | (source.number << 5) :
                                     UINT32_C(0x2a0003e0) | (source.number << 16);
        arm64_asm_word(program, operation | width | target.number);
        return true;
    }
    uint64_t value;
    if (target.stack || !arm64_asm_immediate(instruction->operands[1], &value) ||
        (width == 0 && value > UINT32_MAX && value < UINT64_C(0xffffffff80000000))) {
        return false;
    }
    if (width == 0) {
        value = (uint32_t)value;
    }
    bool emitted = false;
    for (unsigned shift = 0; shift < (width == 0 ? 32U : 64U); shift += 16) {
        uint32_t part = (uint32_t)(value >> shift) & UINT32_C(0xffff);
        if (part != 0 || (!emitted && value == 0)) {
            uint32_t operation = emitted ? UINT32_C(0x72800000) : UINT32_C(0x52800000);
            arm64_asm_word(program, operation | width | ((shift / 16) << 21) | (part << 5) | target.number);
            emitted = true;
        }
    }
    return true;
}

static bool shift_left(char *text, uint64_t *value) {
    return strncmp(text, "lsl ", 4) == 0 && arm64_asm_immediate(generated_trim(text + 4), value);
}

static bool arithmetic(InternalProgram *program, const Arm64AsmInstruction *instruction, Arm64AsmRegister target,
                       bool subtract, bool compare) {
    Arm64AsmRegister left;
    Arm64AsmRegister right;
    uint64_t shift = 0;
    if (!arm64_asm_register(instruction->operands[1], &left) || left.kind != target.kind ||
        (instruction->count == 4 && !shift_left(instruction->operands[3], &shift))) {
        return false;
    }
    uint32_t operation = (target.kind == 'x' ? UINT32_C(0x80000000) : 0) |
                         (subtract ? UINT32_C(0x40000000) : 0) | (compare ? UINT32_C(0x20000000) : 0) |
                         (left.number << 5) | target.number;
    if (arm64_asm_register(instruction->operands[2], &right)) {
        if (target.stack || left.stack || right.stack || right.kind != target.kind || shift >= (target.kind == 'x' ? 64U : 32U)) {
            return false;
        }
        operation |= UINT32_C(0x0b000000) | (right.number << 16) | ((uint32_t)shift << 10);
    } else {
        uint64_t value;
        if ((!compare && target.number == 31 && !target.stack) || (left.number == 31 && !left.stack) ||
            (shift != 0 && shift != 12) || !arm64_asm_immediate(instruction->operands[2], &value) || value > 4095) {
            return false;
        }
        operation |= UINT32_C(0x11000000) | (shift == 12 ? UINT32_C(0x00400000) : 0) | ((uint32_t)value << 10);
    }
    arm64_asm_word(program, operation);
    return true;
}

static bool floating_move(const Arm64AsmInstruction *instruction, Arm64AsmRegister target, uint32_t *word) {
    Arm64AsmRegister source;
    if (!arm64_asm_register(instruction->operands[1], &source) || source.stack || target.stack) {
        return false;
    }
    uint32_t operation;
    if (target.kind == 'd' && source.kind == 'x') {
        operation = UINT32_C(0x9e670000);
    } else if (target.kind == 'x' && source.kind == 'd') {
        operation = UINT32_C(0x9e660000);
    } else if (target.kind == 's' && source.kind == 'w') {
        operation = UINT32_C(0x1e270000);
    } else if (target.kind == 'w' && source.kind == 's') {
        operation = UINT32_C(0x1e260000);
    } else if (target.kind == source.kind && (target.kind == 's' || target.kind == 'd')) {
        operation = target.kind == 's' ? UINT32_C(0x1e204000) : UINT32_C(0x1e604000);
    } else {
        return false;
    }
    *word = operation | (source.number << 5) | target.number;
    return true;
}

static bool status_register(InternalProgram *program, const Arm64AsmInstruction *instruction, bool read) {
    Arm64AsmRegister reg;
    const char *system = instruction->operands[read ? 1 : 0];
    if (!arm64_asm_register(instruction->operands[read ? 0 : 1], &reg) || reg.kind != 'x' || reg.stack ||
        (strcmp(system, "fpcr") != 0 && strcmp(system, "fpsr") != 0)) {
        return false;
    }
    uint32_t operation = read ? UINT32_C(0xd53b4400) : UINT32_C(0xd51b4400);
    arm64_asm_word(program, operation | (system[2] == 's' ? UINT32_C(0x20) : 0) | reg.number);
    return true;
}

bool arm64_asm_instruction(InternalProgram *program, const Arm64AsmInstruction *instruction) {
    const char *name = instruction->name;
    int count = instruction->count;
    if (count == 0 && (strcmp(name, "ret") == 0 || strcmp(name, "nop") == 0)) {
        arm64_asm_word(program, name[0] == 'r' ? UINT32_C(0xd65f03c0) : UINT32_C(0xd503201f));
        return true;
    }
    if (count == 1 && (strcmp(name, ".inst") == 0 || strcmp(name, ".word") == 0)) {
        uint64_t value;
        if (!arm64_asm_immediate(instruction->operands[0], &value) || value > UINT32_MAX) {
            return false;
        }
        arm64_asm_word(program, (uint32_t)value);
        return true;
    }
    if (count == 2 && (strcmp(name, "mrs") == 0 || strcmp(name, "msr") == 0)) {
        return status_register(program, instruction, strcmp(name, "mrs") == 0);
    }
    Arm64AsmRegister target;
    if (count == 0 || !arm64_asm_register(instruction->operands[0], &target)) {
        return false;
    }
    uint32_t word;
    if (count == 2 && (strcmp(name, "ldr") == 0 || strcmp(name, "str") == 0)) {
        if (!arm64_asm_memory(program, instruction->operands[1], target, name[0] == 'l', &word)) {
            return false;
        }
    } else if (count == 2 && strcmp(name, "fmov") == 0) {
        if (!floating_move(instruction, target, &word)) {
            return false;
        }
    } else if (count == 2 && general(target) && strcmp(name, "mov") == 0) {
        return move_integer(program, instruction, target);
    } else if ((count == 3 || count == 4) && general(target) && (strcmp(name, "add") == 0 || strcmp(name, "sub") == 0)) {
        return arithmetic(program, instruction, target, name[0] == 's', false);
    } else if ((count == 2 || count == 3) && general(target) && strcmp(name, "cmp") == 0) {
        Arm64AsmInstruction compare = {.count = count + 1,
                                       .operands = {NULL, instruction->operands[0], instruction->operands[1], instruction->operands[2]}};
        return arithmetic(program, &compare, (Arm64AsmRegister){31, target.kind, false}, true, true);
    } else if (count == 1 && strcmp(name, "blr") == 0 && target.kind == 'x' && target.number < 31) {
        word = UINT32_C(0xd63f0000) | (target.number << 5);
    } else {
        return false;
    }
    arm64_asm_word(program, word);
    return true;
}
#endif
