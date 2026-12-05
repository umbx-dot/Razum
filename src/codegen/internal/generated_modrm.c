#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
static void modrm(InternalProgram *program, EncoderOperation operation, int opcode, int field, GeneratedOperand operand,
                  int immediate_width, uint32_t extra) {
    int base = operand.absolute ? 4 : operand.reg & GENERATED_REGISTER_CODE;
    int reg = field & GENERATED_REGISTER_CODE;
    int index = operand.index;
    if (((field | operand.reg) & GENERATED_BYTE_REX) != 0 && operand.width != 8 && reg < 8 && base < 8 && index <= 8) {
        index += ENCODER_SCALAR_REX_INDEX_BASE;
    }
    uint32_t form = (uint32_t)((opcode & 255) | (reg << 8) | (base << 12) |
               ((operand.width == 8) << 16) | ((operand.kind == GENERATED_MEMORY) << 17) |
               ((opcode & 0x100) << 10) | (immediate_width << 19) |
               (index << 22) | (operand.scale << 27) | ((operand.symbol != 0 || operand.absolute) << 29)) |
               ((uint32_t)(opcode >> 9) << 30);
    int address = operand.displacement_width | (operand.address32 ? ENCODER_SCALAR_ADDRESS32 : 0);
    EncoderInstruction instruction = {
        .operation = operation, .first = (int32_t)form, .second = (uint32_t)operand.displacement,
        .extra = extra, .symbol = operand.symbol != 0 ? operand.symbol : -address
    };
    text_append_bytes(&program->instructions, (const char *)&instruction, sizeof instruction);
}

void generated_modrm(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int immediate_width, uint32_t literal) {
    modrm(program, ENCODER_SCALAR, opcode, field, operand, immediate_width, literal);
}

void generated_modrm_sse_map(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int map, int immediate) {
    uint32_t extra = ((uint32_t)map << 8) | (uint8_t)immediate;
    modrm(program, ENCODER_SSE_MAPPED, opcode | 0x100, field, operand, immediate >= 0, extra);
}

void generated_modrm_locked(InternalProgram *program, int opcode, int field, GeneratedOperand operand,
                            int immediate_width, uint32_t literal) {
    modrm(program, ENCODER_LOCKED_SCALAR, opcode, field, operand, immediate_width, literal);
}

void generated_modrm_avx(InternalProgram *program, int opcode, int field, GeneratedOperand operand, int vector_source,
                         int map, bool ymm, int immediate) {
    uint32_t vex = (uint32_t)vector_source | ((uint32_t)ymm << 4) | ((uint32_t)map << 5);
    int immediate_width = immediate >= 0;
    uint32_t extra = vex | ((uint32_t)(uint8_t)immediate << 8);
    modrm(program, ENCODER_AVX_SCALAR, opcode | 0x100, field, operand, immediate_width, extra);
}
#endif
