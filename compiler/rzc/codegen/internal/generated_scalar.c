#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

typedef struct {
    const char *name;
    int opcode;
    int group;
} ScalarOperation;

static const ScalarOperation OPERATIONS[] = {
    {"mov", 0x89, 0}, {"add", 0x01, 0}, {"or", 0x09, 1}, {"and", 0x21, 4},
    {"adc", 0x11, 2}, {"sbb", 0x19, 3}, {"sub", 0x29, 5}, {"xor", 0x31, 6}, {"cmp", 0x39, 7}, {"test", 0x85, 0},
    {"imul", 0x1af, -1}, {"movsxd", 0x63, -1}, {"lea", 0x8d, -1}, {"popcnt", 0x1b8 | (2 << 9), -1}, {"bsf", 0x1bc, -1},
};

static const ScalarOperation *binary_operation(const char *name) {
    for (size_t index = 0; index < sizeof OPERATIONS / sizeof *OPERATIONS; index++) {
        if (strcmp(name, OPERATIONS[index].name) == 0) {
            return &OPERATIONS[index];
        }
    }
    return NULL;
}

bool generated_arithmetic_opcode(const char *name, int *opcode, int *group) {
    const ScalarOperation *operation = binary_operation(name);
    if (operation == NULL || operation->opcode > 0x31) {
        return false;
    }
    *opcode = operation->opcode;
    *group = operation->group;
    return true;
}

static bool is_location(GeneratedOperand operand) {
    return operand.kind == GENERATED_REGISTER || operand.kind == GENERATED_MEMORY;
}

static bool fits_signed(uint64_t value, uint64_t maximum) {
    return value <= maximum || value >= UINT64_MAX - maximum;
}

static bool binary_immediate(InternalProgram *program, ScalarOperation operation, GeneratedOperand target, uint64_t value) {
    if (target.width == 0) {
        return false;
    }
    if (operation.opcode == 0x89 && target.kind == GENERATED_REGISTER) {
        uint32_t high = target.width == 8 ? (uint32_t)(value >> 32) : 0;
        internal_instruction_extra(program, ENCODER_MOV_LITERAL, target.reg, (uint32_t)value, high);
        return true;
    }
    if (operation.group < 0 || (target.width == 8 && !fits_signed(value, INT32_MAX))) {
        return false;
    }
    if (operation.opcode == 0x89 || operation.opcode == 0x85) {
        generated_modrm(program, operation.opcode == 0x89 ? 0xc7 : 0xf7, 0, target, 4, (uint32_t)value);
    } else {
        bool compact = fits_signed(value, INT8_MAX);
        generated_modrm(program, compact ? 0x83 : 0x81, operation.group, target, compact ? 1 : 4, (uint32_t)value);
    }
    return true;
}

static void register_result(InternalProgram *program, int opcode, GeneratedOperand left, GeneratedOperand right) {
    right.width = left.width;
    if (left.width == 2) {
        opcode |= 3 << 9;
    }
    generated_modrm(program, opcode, left.reg, right, 0, 0);
}

static bool binary(InternalProgram *program, ScalarOperation operation, GeneratedOperand left, GeneratedOperand right) {
    if (operation.opcode == 0x8d || operation.opcode == 0x63) {
        bool address = operation.opcode == 0x8d;
        bool valid_source = address ? right.kind == GENERATED_MEMORY :
            is_location(right) && (right.width == 0 || right.width == 4);
        if (left.kind != GENERATED_REGISTER || left.width < 2 || !valid_source) {
            return false;
        }
        register_result(program, operation.opcode, left, right);
        return true;
    }
    if (!is_location(left) || (left.width != 0 && left.width < 4) || (right.width != 0 && right.width < 4)) {
        return false;
    }
    if (right.kind == GENERATED_IMMEDIATE) {
        return binary_immediate(program, operation, left, right.immediate);
    }
    if (!is_location(right) || (left.kind == GENERATED_MEMORY && right.kind == GENERATED_MEMORY)) {
        return false;
    }
    if (left.width != 0 && right.width != 0 && left.width != right.width) {
        return false;
    }
    left.width = right.width = left.width != 0 ? left.width : right.width;
    if (operation.opcode >= 0x100) {
        if (left.kind != GENERATED_REGISTER) {
            return false;
        }
        generated_modrm(program, operation.opcode, left.reg, right, 0, 0);
    } else if (right.kind == GENERATED_REGISTER) {
        generated_modrm(program, operation.opcode, right.reg, left, 0, 0);
    } else {
        int opcode = operation.opcode == 0x85 ? operation.opcode : operation.opcode + 2;
        generated_modrm(program, opcode, left.reg, right, 0, 0);
    }
    return true;
}

bool generated_imul(InternalProgram *program, GeneratedOperand dest, GeneratedOperand source, GeneratedOperand literal) {
    if (dest.kind != GENERATED_REGISTER || dest.width < 4 || !is_location(source) ||
        (source.width != 0 && source.width != dest.width) || literal.kind != GENERATED_IMMEDIATE ||
        (dest.width == 8 && !fits_signed(literal.immediate, INT32_MAX))) {
        return false;
    }
    source.width = dest.width;
    bool compact = fits_signed(literal.immediate, INT8_MAX);
    generated_modrm(program, compact ? 0x6b : 0x69, dest.reg, source, compact ? 1 : 4, (uint32_t)literal.immediate);
    return true;
}

bool generated_scalar(InternalProgram *program, const char *name, GeneratedOperand left, GeneratedOperand right) {
    static const ScalarOperation unary[] = {
        {"inc", 0xff, 0}, {"dec", 0xff, 1}, {"not", 0xf7, 2}, {"neg", 0xf7, 3},
        {"mul", 0xf7, 4}, {"imul", 0xf7, 5}, {"div", 0xf7, 6}, {"idiv", 0xf7, 7},
    };
    static const ScalarOperation shifts[] = {
        {"rol", 0xc1, 0}, {"ror", 0xc1, 1}, {"rcl", 0xc1, 2}, {"rcr", 0xc1, 3},
        {"shl", 0xc1, 4}, {"sal", 0xc1, 4}, {"shr", 0xc1, 5}, {"sar", 0xc1, 7},
    };
    if ((left.width == 1 || right.width == 1) && generated_byte(program, name, left, right)) {
        return true;
    }
    if ((left.width == 2 || right.width == 2) && generated_word(program, name, left, right)) {
        return true;
    }
    if (right.kind == GENERATED_IMMEDIATE && is_location(left)) {
        if (left.kind == GENERATED_REGISTER && strcmp(name, "imul") == 0) {
            return generated_imul(program, left, left, right);
        }
    }
    bool zero_extend = strcmp(name, "movzx") == 0;
    if ((zero_extend || strcmp(name, "movsx") == 0) && left.kind == GENERATED_REGISTER && left.width >= 2 &&
        is_location(right) && (right.width == 1 || right.width == 2)) {
        int opcode = (zero_extend ? 0x1b6 : 0x1be) + (right.width == 2);
        register_result(program, opcode, left, right);
        return true;
    }
    if (right.kind == GENERATED_INVALID && is_location(left) && left.width != 0) {
        for (size_t i = 0; i < sizeof unary / sizeof *unary; i++) {
            if (strcmp(name, unary[i].name) == 0) {
                int opcode = unary[i].opcode;
                if (left.width == 1) {
                    opcode--;
                } else if (left.width == 2) {
                    opcode |= 3 << 9;
                }
                generated_modrm(program, opcode, unary[i].group, left, 0, 0);
                return true;
            }
        }
    }
    bool shift_literal = right.kind == GENERATED_IMMEDIATE && right.immediate <= UINT8_MAX;
    bool shift_cl = right.kind == GENERATED_REGISTER && right.width == 1 && right.reg == 1;
    if ((shift_literal || shift_cl) && is_location(left) && left.width != 0) {
        for (size_t i = 0; i < sizeof shifts / sizeof *shifts; i++) {
            if (strcmp(name, shifts[i].name) == 0) {
                bool one = shift_literal && right.immediate == 1;
                int opcode = shift_cl ? 0xd3 : one ? 0xd1 : shifts[i].opcode;
                if (left.width == 1) {
                    opcode--;
                } else if (left.width == 2) {
                    opcode |= 3 << 9;
                }
                generated_modrm(program, opcode, shifts[i].group, left, shift_literal && !one ? 1 : 0, (uint32_t)right.immediate);
                return true;
            }
        }
    }
    const ScalarOperation *operation = binary_operation(name);
    if (operation != NULL) {
        return binary(program, *operation, left, right);
    }
    if (name[0] == 'b' && strcmp(name, "bswap") == 0) {
        return right.kind == GENERATED_INVALID && generated_bswap(program, left);
    }
    return name[0] == 'm' && strcmp(name, "movbe") == 0 && generated_movbe(program, left, right);
}
#endif
