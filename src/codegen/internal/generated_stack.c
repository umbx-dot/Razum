#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
static bool stack_register(InternalProgram *program, GeneratedOperand operand, bool push) {
    if (operand.width == 8) {
        internal_instruction(program, push ? ENCODER_PUSH : ENCODER_POP, operand.reg, 0);
        return true;
    }
    if (operand.width != 2) {
        return false;
    }
    uint32_t opcode = (uint32_t)((push ? 0x50 : 0x58) | (operand.reg & 7));
    if (operand.reg >= 8) {
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, 0x4166, 0);
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 1, opcode, 0);
    } else {
        internal_instruction_extra(program, ENCODER_CODE_LITERAL, 2, 0x66 | (opcode << 8), 0);
    }
    return true;
}

static bool stack_immediate(InternalProgram *program, uint64_t value, int width, bool strict) {
    bool word = width == 2;
    bool compact = value <= INT8_MAX || value >= UINT64_MAX - INT8_MAX;
    if (word) {
        if (value > UINT16_MAX && value < UINT64_MAX - INT16_MAX) {
            return false;
        }
        uint16_t literal = (uint16_t)value;
        compact = literal <= INT8_MAX || literal >= UINT16_MAX - INT8_MAX;
    } else if ((width == 1 && !compact) || (width == 4 && compact && !strict) ||
               (value > INT32_MAX && value < UINT64_MAX - INT32_MAX)) {
        return false;
    }
    bool byte = width == 1 || (!strict && compact);
    uint32_t opcode = byte ? 0x6a : 0x68;
    internal_instruction_extra(program, ENCODER_CODE_LITERAL, word ? 2 : 1, word ? 0x66 | (opcode << 8) : opcode, 0);
    int size = byte ? 1 : word ? 2 : 4;
    internal_instruction_extra(program, ENCODER_CODE_LITERAL, size, (uint32_t)value, 0);
    return true;
}

bool generated_stack(GeneratedAssembly *assembly, char *arguments, bool push) {
    InternalProgram *program = &assembly->program;
    GeneratedOperand operand;
    if (generated_register(arguments, &operand)) {
        return operand.kind == GENERATED_REGISTER && stack_register(program, operand, push);
    }
    bool strict = assembly_word_matches(arguments, "strict ", 7);
    if (strict) {
        arguments = generated_trim(arguments + 7);
    }
    static const char *const qualifiers[] = {"byte ", "word ", "dword ", "qword "};
    int width = 0;
    for (int index = 0; index < 4; index++) {
        size_t length = index < 2 ? 5 : 6;
        if (assembly_word_matches(arguments, qualifiers[index], length)) {
            width = 1 << index;
            arguments = generated_trim(arguments + length);
            break;
        }
    }
    operand = generated_operand(assembly, arguments);
    if (operand.kind == GENERATED_IMMEDIATE) {
        return push && stack_immediate(program, operand.immediate, width, strict);
    }
    if (operand.kind == GENERATED_REGISTER) {
        return (width == 0 || operand.width == width) && stack_register(program, operand, push);
    }
    if (operand.kind != GENERATED_MEMORY || operand.width != 0 || (width != 0 && width != 2 && width != 8)) {
        return false;
    }
    int opcode = push ? 0xff : 0x8f;
    if (width == 2) {
        opcode |= 3 << 9;
    }
    generated_modrm(program, opcode, push ? 6 : 0, operand, 0, 0);
    return true;
}
#endif
