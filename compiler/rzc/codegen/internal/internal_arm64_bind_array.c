#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_bind_array(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || symbol->length_label == NULL || !internal_arm64_array(program, value)) {
        return false;
    }
    if (replaces) {
        internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
        internal_instruction(program, ENCODER_PUSH, ENCODER_RDX, 0);
        internal_arm64_release(program, offset + 32);
        internal_instruction(program, ENCODER_POP, ENCODER_RDX, 0);
        internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    }
    internal_arm64_stack(program, false, ENCODER_RAX, offset, 8, false);
    internal_arm64_stack(program, false, ENCODER_RDX, offset + 8, 8, false);
    return true;
}
#endif
