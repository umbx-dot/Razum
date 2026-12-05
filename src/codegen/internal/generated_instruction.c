#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

static int condition_code(const char *name) {
    static const char *const names[] = {
        "o", "no", "b", "ae", "e", "ne", "be", "a",
        "s", "ns", "p", "np", "l", "ge", "le", "g",
    };
    if (strcmp(name, "c") == 0 || strcmp(name, "nc") == 0) {
        return name[0] == 'c' ? 2 : 3;
    }
    if (strcmp(name, "z") == 0) {
        return 4;
    }
    if (strcmp(name, "nz") == 0) {
        return 5;
    }
    for (int index = 0; index < 16; index++) {
        if (strcmp(name, names[index]) == 0) {
            return index;
        }
    }
    static const char *const aliases[] = {
        "", "", "nae", "nb", "", "", "na", "nbe",
        "", "", "pe", "po", "nge", "nl", "ng", "nle",
    };
    for (int index = 2; index < 16; index++) {
        if (aliases[index][0] != '\0' && strcmp(name, aliases[index]) == 0) {
            return index;
        }
    }
    return -1;
}

static bool bmi_shift(InternalProgram *program, const char *name, GeneratedOperand dest, GeneratedOperand source, GeneratedOperand count) {
    if (dest.kind != GENERATED_REGISTER || source.kind != GENERATED_REGISTER || count.kind != GENERATED_REGISTER ||
        dest.width != 8 || source.width != 8 || count.width != 8) {
        return false;
    }
    uint32_t prefix;
    if (strcmp(name, "shlx") == 0) {
        prefix = 1;
    } else if (strcmp(name, "sarx") == 0) {
        prefix = 2;
    } else if (strcmp(name, "shrx") == 0) {
        prefix = 3;
    } else {
        return false;
    }
    internal_instruction(program, ENCODER_BMI_SHIFT, dest.reg | (source.reg << 4) | (count.reg << 8), prefix);
    return true;
}

static int import_index(const GeneratedAssembly *assembly, const char *memory) {
    size_t length = strlen(memory);
    if (length <= 6 || memory[length - 1] != ']' || strncmp(memory, "[iat@", 5) != 0) {
        return -1;
    }
    const char *name = memory + 5;
    size_t name_length = length - 6;
    for (int index = 0; index < assembly->imports->count; index++) {
        const char *import = LIST_AT(*assembly->imports, const char, index);
        if (strlen(import) == name_length && memcmp(name, import, name_length) == 0) {
            return index;
        }
    }
    return -1;
}

static bool locked_instruction(GeneratedAssembly *assembly, char *instruction) {
    assembly_lower_word(instruction);
    char *arguments = strpbrk(instruction, " \t");
    if (arguments == NULL) {
        return false;
    }
    *arguments++ = '\0';
    if (instruction[0] == 'b' && instruction[1] == 't') {
        return generated_bit_test(assembly, instruction, arguments, true);
    }
    return generated_atomic(assembly, instruction, arguments, true);
}

bool generated_instruction(GeneratedAssembly *assembly, char *line) {
    char *arguments = strpbrk(line, " \t");
    if (arguments == NULL) {
        EncoderOperation operation;
        if (strcmp(line, "ret") == 0) {
            operation = ENCODER_RET;
        } else if (strcmp(line, "nop") == 0) {
            operation = ENCODER_NOP;
        } else if (strcmp(line, "syscall") == 0) {
            operation = ENCODER_SYSCALL;
        } else if (strcmp(line, "clc") == 0) {
            operation = ENCODER_CLC;
        } else if (strcmp(line, "stc") == 0) {
            operation = ENCODER_STC;
        } else if (strcmp(line, "cpuid") == 0) {
            operation = ENCODER_CPUID;
        } else if (strcmp(line, "rdtsc") == 0) {
            operation = ENCODER_RDTSC;
        } else if (strcmp(line, "pause") == 0) {
            operation = ENCODER_PAUSE;
        } else if (strcmp(line, "ud2") == 0) {
            operation = ENCODER_TRAP;
        } else if (strcmp(line, "vzeroupper") == 0) {
            operation = ENCODER_VZEROUPPER;
        } else if (strcmp(line, "cdq") == 0) {
            operation = ENCODER_CDQ;
        } else if (strcmp(line, "cqo") == 0) {
            operation = ENCODER_CQO;
        } else {
            GeneratedOperand none = {0};
            return generated_fixed_opcode(&assembly->program, line) ||
                   generated_string_instruction(&assembly->program, line, 0) ||
                   (line[0] == 'f' && generated_x87(&assembly->program, line, none, none));
        }
        internal_instruction(&assembly->program, operation, 0, 0);
        return true;
    }
    *arguments++ = '\0';
    arguments = generated_trim(arguments);
    if (strcmp(line, "ret") == 0) {
        uint64_t bytes;
        if (!assembly_integer_expression(arguments, &bytes) || bytes > UINT16_MAX) {
            return false;
        }
        internal_instruction_extra(&assembly->program, ENCODER_CODE_LITERAL, 1, 0xc2, 0);
        internal_instruction_extra(&assembly->program, ENCODER_CODE_LITERAL, 2, (uint32_t)bytes, 0);
        return true;
    }
    if (strcmp(line, "lock") == 0) {
        return locked_instruction(assembly, arguments);
    }
    if (line[0] == 'b' && line[1] == 't') {
        return generated_bit_test(assembly, line, arguments, false);
    }
    if ((line[0] == 'x' && (strcmp(line, "xadd") == 0 || strcmp(line, "xchg") == 0)) ||
        (line[0] == 'c' && strncmp(line, "cmpxchg", 7) == 0)) {
        return generated_atomic(assembly, line, arguments, false);
    }
    if (line[0] == 'r' && (strcmp(line, "rep") == 0 || strcmp(line, "repe") == 0 || strcmp(line, "repz") == 0 ||
                           strcmp(line, "repne") == 0 || strcmp(line, "repnz") == 0)) {
        assembly_lower_word(arguments);
        return generated_string_instruction(&assembly->program, arguments, line[3] == 'n' ? 0xf2 : 0xf3);
    }
    bool push = strcmp(line, "push") == 0;
    if (push || strcmp(line, "pop") == 0) {
        return generated_stack(assembly, arguments, push);
    }
    if (strncmp(line, "loop", 4) == 0 || strcmp(line, "jrcxz") == 0 || strcmp(line, "jecxz") == 0 ||
        strcmp(line, "a32") == 0 || strcmp(line, "a64") == 0) {
        return generated_counter_branch(assembly, line, arguments);
    }
    bool call = strcmp(line, "call") == 0;
    bool jump = strcmp(line, "jmp") == 0;
    uint32_t branch_width = 0;
    if (call || line[0] == 'j') {
        if (assembly_word_matches(arguments, "short", 5) && (arguments[5] == ' ' || arguments[5] == '\t')) {
            if (call) {
                return false;
            }
            branch_width = ENCODER_BRANCH_SHORT;
            arguments = generated_trim(arguments + 6);
        } else if (assembly_word_matches(arguments, "near", 4) && (arguments[4] == ' ' || arguments[4] == '\t')) {
            branch_width = ENCODER_BRANCH_NEAR;
            arguments = generated_trim(arguments + 5);
        }
    }
    if (call && assembly->program.windows && strncmp(arguments, "[iat@", 5) == 0) {
        int index = import_index(assembly, arguments);
        if (index < 0) {
            return false;
        }
        bool foreign = assembly->program.import_symbols.length != 0;
        internal_instruction(&assembly->program, foreign ? ENCODER_CALL_IMPORT : ENCODER_CALL_RIP,
                             foreign ? index : rzc_pe_import_slot(index), 0);
        return true;
    }
    if (assembly->declared_externals.count != 0 && branch_width != ENCODER_BRANCH_SHORT && (call || line[0] == 'j')) {
        int opcode = call ? 0xe8 : jump ? 0xe9 : 0x80 + condition_code(line + 1);
        if (opcode >= 0x80 && generated_external_branch(assembly, arguments, opcode)) {
            return true;
        }
    }
    if ((call || jump) && arguments[0] != '$' && arguments[0] != '.' && strncmp(arguments, "rz@", 3) != 0 && strncmp(arguments, "rzfn@", 5) != 0) {
        GeneratedOperand target = generated_operand(assembly, arguments);
        if (branch_width == ENCODER_BRANCH_SHORT || (target.kind != GENERATED_REGISTER && target.kind != GENERATED_MEMORY) ||
            (target.width != 0 && target.width != 8)) {
            return false;
        }
        target.width = 0;
        generated_modrm(&assembly->program, 0xff, jump ? 4 : 2, target, 0, 0);
        return true;
    }
    if (line[0] == 'j' || call) {
        EncoderOperation operation = call ? ENCODER_CALL : ENCODER_JUMP;
        int flag = 0;
        if (line[0] == 'j' && !jump) {
            flag = condition_code(line + 1);
            if (flag < 0) {
                return false;
            }
            operation = ENCODER_JUMP_IF;
        }
        GeneratedSymbol *label = generated_label(assembly, arguments);
        if (label == NULL) {
            return false;
        }
        internal_instruction_extra(&assembly->program, operation, label->value, (uint32_t)flag, branch_width);
        return true;
    }
    char *second = assembly_operand_comma(arguments);
    char *third = NULL;
    GeneratedOperand right = {0};
    if (second != NULL) {
        *second++ = '\0';
        third = assembly_operand_comma(second);
        if (third != NULL) {
            *third++ = '\0';
        }
        second = generated_trim(second);
        if (third == NULL && assembly->program.windows && strcmp(line, "mov") == 0) {
            const char *memory = assembly_word_matches(second, "qword ", 6) ? generated_trim(second + 6) : second;
            if (strncmp(memory, "[iat@", 5) == 0) {
                GeneratedOperand destination = generated_operand(assembly, arguments);
                int index = import_index(assembly, memory);
                if (destination.kind != GENERATED_REGISTER || destination.width != 8 || index < 0) {
                    return false;
                }
                if (assembly->program.import_symbols.length != 0) {
                    internal_instruction(&assembly->program, ENCODER_LOAD_IMPORT, index, (uint32_t)destination.reg);
                } else {
                    internal_instruction(&assembly->program, ENCODER_LOAD_RIP, destination.reg, (uint32_t)rzc_pe_import_slot(index));
                }
                return true;
            }
        }
        right = generated_operand(assembly, second);
        if (right.kind == GENERATED_INVALID) {
            return false;
        }
    }
    GeneratedOperand left = line[0] == 'f' ? generated_x87_operand(assembly, arguments) : generated_operand(assembly, arguments);
    if (third == NULL && line[0] == 'c' && line[1] == 'r' && strcmp(line, "crc32") == 0) {
        return generated_crc32(&assembly->program, left, right);
    }
    if (!generated_byte_registers_compatible(left, right)) {
        return false;
    }
    if (third != NULL) {
        char *fourth = assembly_operand_comma(third);
        GeneratedOperand immediate = {0};
        if (fourth != NULL) {
            *fourth++ = '\0';
            immediate = generated_operand(assembly, fourth);
            if (line[0] != 'v' || immediate.kind != GENERATED_IMMEDIATE) {
                return false;
            }
        }
        GeneratedOperand last = generated_operand(assembly, third);
        if (last.kind == GENERATED_INVALID || (fourth != NULL && last.kind != GENERATED_VECTOR && last.kind != GENERATED_MEMORY)) {
            return false;
        }
        if (left.kind == GENERATED_VECTOR) {
            if (line[0] == 'v') {
                return generated_avx(&assembly->program, line, left, right, last, immediate);
            }
            return left.width != 32 && right.width != 32 && generated_sse(&assembly->program, line, left, right, last);
        }
        if (fourth != NULL) {
            return false;
        }
        if (strcmp(line, "imul") == 0) {
            return generated_imul(&assembly->program, left, right, last);
        }
        return bmi_shift(&assembly->program, line, left, right, last) ||
               generated_bmi2(&assembly->program, line, left, right, last);
    }
    if (left.kind == GENERATED_MEMORY && left.width == 4 && right.kind == GENERATED_INVALID) {
        bool store = strcmp(line, "stmxcsr") == 0;
        if (store || strcmp(line, "ldmxcsr") == 0) {
            generated_modrm(&assembly->program, 0x1ae, store ? 3 : 2, left, 0, 0);
            return true;
        }
    }
    if (line[0] == 'f') {
        return left.kind != GENERATED_INVALID && generated_x87(&assembly->program, line, left, right);
    }
    if (left.kind == GENERATED_VECTOR || right.kind == GENERATED_VECTOR) {
        GeneratedOperand none = {0};
        if (line[0] == 'v') {
            return generated_avx(&assembly->program, line, left, right, none, none);
        }
        return left.width != 32 && right.width != 32 && generated_sse(&assembly->program, line, left, right, none);
    }
    if (strncmp(line, "set", 3) == 0 && right.kind == GENERATED_INVALID &&
        ((left.kind == GENERATED_REGISTER && left.width == 1) ||
         (left.kind == GENERATED_MEMORY && (left.width == 0 || left.width == 1)))) {
        int flag = condition_code(line + 3);
        if (flag >= 0) {
            generated_modrm(&assembly->program, 0x190 + flag, 0, left, 0, 0);
            return true;
        }
    }
    if (strncmp(line, "cmov", 4) == 0 && left.kind == GENERATED_REGISTER && left.width >= 2 &&
        (right.kind == GENERATED_REGISTER || right.kind == GENERATED_MEMORY) &&
        (right.width == 0 || right.width == left.width)) {
        int flag = condition_code(line + 4);
        if (flag >= 0) {
            right.width = left.width;
            int opcode = 0x140 + flag;
            if (left.width == 2) {
                opcode |= 3 << 9;
            }
            generated_modrm(&assembly->program, opcode, left.reg, right, 0, 0);
            return true;
        }
    }
    return generated_scalar(&assembly->program, line, left, right);
}
#endif
