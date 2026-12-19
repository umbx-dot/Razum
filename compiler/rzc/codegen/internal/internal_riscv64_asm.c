#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <string.h>

#include "codegen/internal/generated_assembly.h"
#include "common/arena.h"
#include "common/diagnostics.h"

static bool operands(char *text, Riscv64AsmInstruction *instruction) {
    char *start = generated_trim(text);
    if (*start == '\0') {
        return true;
    }
    bool memory = false;
    for (char *at = start; ; at++) {
        if (*at == '[') {
            if (memory) {
                return false;
            }
            memory = true;
        } else if (*at == ']') {
            if (!memory) {
                return false;
            }
            memory = false;
        }
        bool end = *at == '\0';
        if (end || (*at == ',' && !memory)) {
            if (memory || instruction->count == 4) {
                return false;
            }
            *at = '\0';
            instruction->operands[instruction->count++] = generated_trim(start);
            if (*instruction->operands[instruction->count - 1] == '\0') {
                return false;
            }
            if (end) {
                return true;
            }
            start = at + 1;
        }
    }
}

InternalFlow internal_riscv64_asm(InternalProgram *program, const char *text, const char *path, int line) {
    if (text == NULL) {
        return INTERNAL_UNSUPPORTED;
    }
    const char *first = text + strspn(text, " \t\r\n");
    if (strncmp(first, "ud2", 3) == 0 && first[3 + strspn(first + 3, " \t\r\n")] == '\0') {
        internal_instruction(program, ENCODER_TRAP, 0, 0);
        return INTERNAL_CONTINUES;
    }
    InternalFlow flow = INTERNAL_CONTINUES;
    for (const char *cursor = text; *cursor != '\0'; line++) {
        size_t length = strcspn(cursor, "\n");
        char *input = arena_copy_text(cursor, length);
        cursor += length + (cursor[length] == '\n');
        char *comment = strchr(input, ';');
        char *slash = strstr(input, "//");
        if (slash != NULL && (comment == NULL || slash < comment)) {
            comment = slash;
        }
        if (comment != NULL) {
            *comment = '\0';
        }
        char *name = generated_trim(input);
        if (*name == '\0') {
            continue;
        }
        char *arguments = name + strcspn(name, " \t");
        char *colon = strchr(name, ':');
        if (colon != NULL && colon <= arguments) {
            *colon = '\0';
            int label = arm64_asm_label(program, name, text, path, line, ARM64_ASM_DEFINITION);
            if (label < 0) {
                diagnostic_source_path = path;
                compile_error(line, 1, "invalid RISC-V64 assembly label '%s'", name);
            }
            internal_instruction(program, ENCODER_LABEL, label, 0);
            flow = INTERNAL_CONTINUES;
            name = generated_trim(colon + 1);
            if (*name == '\0') {
                continue;
            }
            arguments = name + strcspn(name, " \t");
        }
        if (*arguments != '\0') {
            *arguments++ = '\0';
        }
        Riscv64AsmInstruction instruction = {.name = name};
        bool valid = operands(arguments, &instruction);
        if (valid && (strcmp(name, "extern") == 0 || strcmp(name, ".extern") == 0) && instruction.count != 0) {
            for (int index = 0; index < instruction.count; index++) {
                if (arm64_asm_label(program, instruction.operands[index], NULL, path, line, ARM64_ASM_EXTERNAL) < 0) {
                    diagnostic_source_path = path;
                    compile_error(line, 1, "invalid RISC-V64 external symbol '%s'", instruction.operands[index]);
                }
            }
            continue;
        }
        if (valid && strcmp(name, ".text") == 0 && instruction.count == 0) {
            continue;
        }
        if (valid && strcmp(name, "ret") == 0 && instruction.count == 0 && program->function != NULL) {
            if (program->function->has_managed_values) {
                diagnostic_source_path = path;
                compile_error(line, 1, "return from Razum when a function has managed values");
            }
            ValueType type = program->function->return_type;
            if (is_integer(type) || type == TYPE_BOOL) {
                internal_riscv64_narrow(program, type);
            }
            internal_return(program, -1);
            flow = INTERNAL_RETURNS;
            continue;
        }
        if (strcmp(name, "nop") == 0) {
            return INTERNAL_UNSUPPORTED;
        }
        flow = INTERNAL_CONTINUES;
        if (!valid || (!riscv64_asm_branch(program, &instruction, text, path, line) && !riscv64_asm_instruction(program, &instruction))) {
            if (program->function != NULL) {
                return INTERNAL_UNSUPPORTED;
            }
            diagnostic_source_path = path;
            compile_error(line, 1, "unsupported or invalid RISC-V64 assembly instruction '%s'", name);
        }
    }
    return flow;
}
#endif
