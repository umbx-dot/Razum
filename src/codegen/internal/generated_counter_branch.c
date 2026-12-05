#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include <string.h>

bool generated_counter_branch(GeneratedAssembly *assembly, const char *name, char *arguments) {
    bool address32 = strcmp(name, "a32") == 0;
    bool address64 = strcmp(name, "a64") == 0;
    if (address32 || address64) {
        char *end = strpbrk(arguments, " \t");
        if (end == NULL) {
            return false;
        }
        *end++ = '\0';
        assembly_lower_word(arguments);
        name = arguments;
        arguments = generated_trim(end);
    }
    uint32_t opcode;
    if (strcmp(name, "loop") == 0) {
        opcode = 0xe2;
    } else if (strcmp(name, "loope") == 0 || strcmp(name, "loopz") == 0) {
        opcode = 0xe1;
    } else if (strcmp(name, "loopne") == 0 || strcmp(name, "loopnz") == 0) {
        opcode = 0xe0;
    } else if ((strcmp(name, "jecxz") == 0 && !address64) || (strcmp(name, "jrcxz") == 0 && !address32)) {
        opcode = 0xe3;
        address32 = name[1] == 'e';
    } else {
        return false;
    }
    if (assembly_word_matches(arguments, "short", 5) && (arguments[5] == ' ' || arguments[5] == '\t')) {
        arguments = generated_trim(arguments + 6);
    } else if (assembly_word_matches(arguments, "near", 4) && (arguments[4] == ' ' || arguments[4] == '\t')) {
        arguments = generated_trim(arguments + 5);
    }
    int label;
    if (strcmp(arguments, "$") == 0) {
        label = internal_label(&assembly->program);
        internal_instruction(&assembly->program, ENCODER_LABEL, label, 0);
    } else {
        GeneratedSymbol *target = generated_label(assembly, arguments);
        if (target == NULL) {
            return false;
        }
        label = target->value;
    }
    internal_instruction_extra(&assembly->program, ENCODER_COUNTER_BRANCH, label, opcode, address32);
    return true;
}
#endif
