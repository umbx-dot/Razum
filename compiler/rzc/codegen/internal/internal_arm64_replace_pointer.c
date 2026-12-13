#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
bool internal_arm64_replace_pointer(InternalProgram *program, const Symbol *symbol, const Expression *value) {
    int offset = internal_local(program, symbol);
    if (offset < 0 || !internal_arm64_value(program, value, TYPE_POINTER)) {
        return false;
    }
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    internal_arm64_release(program, offset + 16);
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    internal_arm64_stack(program, false, ENCODER_RAX, offset, 8, false);
    return true;
}
#endif
