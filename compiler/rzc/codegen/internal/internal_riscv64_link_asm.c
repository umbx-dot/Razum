#include "codegen/internal/riscv64_assembly.h"

#ifdef RAZUM_RISCV64_ENCODER
#include <limits.h>
#include <string.h>

#include "common/arena.h"
#include "common/diagnostics.h"
#include "linking/linking.h"

void internal_riscv64_link_asm(InternalProgram *program, const PointerList *units, TextBuffer *symbols, TextBuffer *names) {
    program->function = NULL;
    for (int index = 0; index < program->arm64_asm_references.count; index++) {
        const Arm64AsmLabel *label = LIST_AT(program->arm64_asm_references, Arm64AsmLabel, index);
        if (label->defined) {
            continue;
        }
        const AsmUnit *definition = NULL;
        if (label->scope == NULL && units != NULL) {
            for (int unit = 0; unit < units->count; unit++) {
                const AsmUnit *candidate = LIST_AT(*units, AsmUnit, unit);
                if (strncmp(candidate->origin, "<rzc>/", 6) != 0 && unit_defines(candidate, label->name)) {
                    if (definition != NULL) {
                        diagnostic_source_path = label->path;
                        compile_error(label->line, 1, "'%s' is defined in both %s and %s", label->name, definition->origin, candidate->origin);
                    }
                    definition = candidate;
                }
            }
        }
        if (definition != NULL) {
            internal_riscv64_asm(program, definition->text, definition->origin, 1);
        }
    }
    int *externals = NULL;
    for (int index = 0; index < program->arm64_asm_references.count; index++) {
        const Arm64AsmLabel *label = LIST_AT(program->arm64_asm_references, Arm64AsmLabel, index);
        if (label->defined) {
            continue;
        }
        diagnostic_source_path = label->path;
        if (!label->external) {
            compile_error(label->line, 1, "undefined RISC-V64 assembly label '%s'", label->name);
        }
        if (!program->arm64_relocatable || symbols == NULL || names == NULL) {
            compile_error(label->line, 1, "RISC-V64 external symbol '%s' requires --object and a native linker", label->name);
        }
        size_t count = symbols->length / sizeof(EncoderObjectSymbol);
        if (count >= INT_MAX || names->length >= INT_MAX) {
            fatal_error("too many RISC-V64 external symbols");
        }
        if (externals == NULL) {
            externals = arena_alloc((size_t)program->label_count * sizeof *externals);
        }
        externals[label->number] = (int)count + 1;
        EncoderObjectSymbol symbol = {.label = -1, .name = (int)names->length};
        text_append_bytes(symbols, (const char *)&symbol, sizeof symbol);
        text_append_bytes(names, label->name, strlen(label->name) + 1);
    }
    if (externals == NULL) {
        return;
    }
    EncoderInstruction *instructions = (EncoderInstruction *)program->instructions.data;
    size_t count = program->instructions.length / sizeof *instructions;
    for (size_t index = 0; index < count; index++) {
        EncoderInstruction *instruction = &instructions[index];
        int operation = instruction->operation;
        if (operation != ENCODER_CALL && operation != ENCODER_JUMP && operation != ENCODER_JUMP_IF) {
            continue;
        }
        int external = externals[instruction->first];
        if (external != 0) {
            instruction->first = external - 1;
            instruction->extra = instruction->second;
            instruction->second = (uint32_t)operation;
            instruction->operation = ENCODER_RISCV64_EXTERNAL_BRANCH;
        }
    }
}
#endif
