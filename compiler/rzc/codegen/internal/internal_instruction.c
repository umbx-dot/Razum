#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
void internal_instruction(InternalProgram *program, EncoderOperation operation, int first, uint32_t second) {
    internal_instruction_extra(program, operation, first, second, 0);
}

void internal_instruction_extra(InternalProgram *program, EncoderOperation operation, int first, uint32_t second, uint32_t extra) {
    if (program->cpu == TARGET_CPU_ARM64 && program->arm64_relocatable && operation == ENCODER_DATA_ADDRESS) {
        operation = ENCODER_ARM64_LITERAL_ADDRESS;
    }
    EncoderInstruction instruction = {.operation = operation, .first = first, .second = second, .extra = extra};
    text_append_bytes(&program->instructions, (const char *)&instruction, sizeof instruction);
}
#endif
