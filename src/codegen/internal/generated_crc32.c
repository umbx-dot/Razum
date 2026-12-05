#include "codegen/internal/generated_assembly.h"

#ifdef RAZUM_INTERNAL_ENCODER
bool generated_crc32(InternalProgram *program, GeneratedOperand destination, GeneratedOperand source) {
    if (destination.kind != GENERATED_REGISTER || destination.width < 4 ||
        (source.kind != GENERATED_REGISTER && source.kind != GENERATED_MEMORY)) {
        return false;
    }
    int source_width = source.width == 0 ? 1 : source.width;
    destination.width = source_width == 8 ? 8 : 4;
    if (!generated_byte_registers_compatible(destination, source)) {
        return false;
    }
    enum { PREFIX_F2 = 1 << 9, MAP_0F38 = 2 };
    int opcode = PREFIX_F2 | (source_width == 1 ? 0xf0 : 0xf1);
    int map = MAP_0F38 | (source_width == 2 ? ENCODER_LEGACY_WORD_PREFIX : 0);
    source.width = destination.width;
    generated_modrm_sse_map(program, opcode, destination.reg, source, map, -1);
    return true;
}
#endif
