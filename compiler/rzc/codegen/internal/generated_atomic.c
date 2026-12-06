#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static void emit_atomic(InternalProgram *program, int opcode, int field, GeneratedOperand target, bool locked) {
    if (target.width == 2) {
        opcode |= 3 << 9;
    }
    if (locked) {
        generated_modrm_locked(program, opcode, field, target, 0, 0);
    } else {
        generated_modrm(program, opcode, field, target, 0, 0);
    }
}

static bool paired(GeneratedAssembly *assembly, const char *name, char *arguments, bool locked) {
    bool wide = strcmp(name, "cmpxchg16b") == 0;
    bool oword = wide && assembly_word_matches(arguments, "oword ", 6);
    GeneratedOperand target = generated_operand(assembly, oword ? arguments + 6 : arguments);
    if (target.kind != GENERATED_MEMORY || (target.width != 0 && (wide || target.width != 8))) {
        return false;
    }
    target.width = wide ? 8 : 4;
    emit_atomic(&assembly->program, 0x1c7, 1, target, locked);
    return true;
}

static bool locked_unary(InternalProgram *program, const char *name, GeneratedOperand target) {
    if (target.kind != GENERATED_MEMORY || target.width == 0) {
        return false;
    }
    bool byte = target.width == 1;
    if (strcmp(name, "inc") == 0 || strcmp(name, "dec") == 0) {
        emit_atomic(program, byte ? 0xfe : 0xff, name[0] == 'i' ? 0 : 1, target, true);
        return true;
    }
    if (strcmp(name, "not") == 0 || strcmp(name, "neg") == 0) {
        emit_atomic(program, byte ? 0xf6 : 0xf7, name[1] == 'o' ? 2 : 3, target, true);
        return true;
    }
    return false;
}

static bool accumulator_exchange(InternalProgram *program, GeneratedOperand target, GeneratedOperand source) {
    if (target.kind != GENERATED_REGISTER || target.width == 1 || (target.reg != 0 && source.reg != 0) ||
        (target.width == 4 && target.reg == source.reg)) {
        return false;
    }
    int reg = target.reg | source.reg;
    uint32_t opcode = (uint32_t)(0x90 | (reg & 7));
    uint32_t rex = (uint32_t)((target.width == 8 ? 8 : 0) | (reg >> 3));
    if (rex != 0 && target.width == 2) {
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, 0x66, 0);
    }
    uint32_t prefix = rex != 0 ? 0x40 | rex : target.width == 2 ? 0x66 : 0;
    internal_instruction_extra(program, ENCODER_CODE_LITERAL, prefix == 0 ? 1 : 2,
                               prefix == 0 ? opcode : prefix | (opcode << 8), 0);
    return true;
}

static bool locked_arithmetic(InternalProgram *program, const char *name, GeneratedOperand target, GeneratedOperand source) {
    int opcode, group;
    if (target.kind != GENERATED_MEMORY || !generated_arithmetic_opcode(name, &opcode, &group)) {
        return false;
    }
    if (source.kind == GENERATED_REGISTER) {
        if (target.width != 0 && target.width != source.width) {
            return false;
        }
        target.width = source.width;
        emit_atomic(program, opcode - (target.width == 1), source.reg, target, true);
        return true;
    }
    if (source.kind != GENERATED_IMMEDIATE) {
        return false;
    }
    int width = target.width == 0 ? 1 : target.width;
    uint32_t mask = width == 1 ? UINT8_MAX : width == 2 ? UINT16_MAX : UINT32_MAX;
    uint32_t maximum = width == 8 ? INT32_MAX : mask;
    uint64_t value = source.immediate;
    if (value > maximum && value < UINT64_MAX - (mask >> 1)) {
        return false;
    }
    bool word = width == 2;
    uint32_t literal = (uint32_t)value & mask;
    bool compact = literal <= INT8_MAX || literal >= mask - INT8_MAX;
    opcode = width == 1 ? 0x80 : compact ? 0x83 : 0x81;
    if (word) {
        opcode |= 3 << 9;
    }
    target.width = width;
    int size = width == 1 || compact ? 1 : word ? 2 : 4;
    generated_modrm_locked(program, opcode, group, target, size, literal);
    return true;
}

bool generated_atomic(GeneratedAssembly *assembly, const char *name, char *arguments, bool locked) {
    arguments = generated_trim(arguments);
    if (strcmp(name, "cmpxchg8b") == 0 || strcmp(name, "cmpxchg16b") == 0) {
        return paired(assembly, name, arguments, locked);
    }
    char *source_text = strchr(arguments, ',');
    if (source_text != NULL) {
        *source_text++ = '\0';
    }
    GeneratedOperand target = generated_operand(assembly, arguments);
    if (source_text == NULL) {
        return locked && locked_unary(&assembly->program, name, target);
    }
    GeneratedOperand source = generated_operand(assembly, source_text);
    if (!generated_byte_registers_compatible(target, source)) {
        return false;
    }
    bool exchange = strcmp(name, "xchg") == 0;
    int byte_opcode;
    if (exchange) {
        byte_opcode = 0x86;
    } else if (strcmp(name, "xadd") == 0) {
        byte_opcode = 0x1c0;
    } else if (strcmp(name, "cmpxchg") == 0) {
        byte_opcode = 0x1b0;
    } else {
        return locked && locked_arithmetic(&assembly->program, name, target, source);
    }
    if (exchange && target.kind == GENERATED_REGISTER &&
        (source.kind == GENERATED_MEMORY || source.kind == GENERATED_REGISTER)) {
        GeneratedOperand temporary = source;
        source = target;
        target = temporary;
    }
    if (source.kind != GENERATED_REGISTER || (target.kind != GENERATED_MEMORY && (locked || target.kind != GENERATED_REGISTER)) ||
        (target.width != 0 && source.width != target.width)) {
        return false;
    }
    target.width = source.width;
    if (exchange && !locked && accumulator_exchange(&assembly->program, target, source)) {
        return true;
    }
    emit_atomic(&assembly->program, byte_opcode + (target.width != 1), source.reg, target, locked);
    return true;
}
#endif
