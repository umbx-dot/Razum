#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_save(InternalProgram *program, bool pair) {
    internal_instruction(program, ENCODER_PUSH, ENCODER_RAX, 0);
    if (pair) {
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, 4);
    }
    program->spills++;
}

void internal_linux32_restore(InternalProgram *program, bool pair) {
    if (pair) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RCX, 4);
    }
    internal_instruction(program, ENCODER_POP, ENCODER_RAX, 0);
    program->spills--;
}

bool internal_linux32_bind(InternalProgram *program, const Symbol *symbol, const Expression *value, bool replaces) {
    int offset = internal_local(program, symbol);
    bool array = symbol->type == TYPE_ARRAY;
    if (offset < 0 || value == NULL || (array && !symbol->length_label) ||
        !(array ? internal_linux32_array(program, value) : internal_expression(program, value))) {
        return false;
    }
    if (replaces) {
        internal_linux32_save(program, array);
        internal_linux32_release(program, offset + 8);
        internal_linux32_restore(program, array);
    }
    internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RAX, (uint32_t)offset);
    if (array) {
        internal_instruction(program, ENCODER_STORE_STACK32, ENCODER_RCX, (uint32_t)offset + 4);
    }
    return true;
}
#endif
