#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
void internal_linux32_release(InternalProgram *program, int offset) {
    if (!program->release_array_label) {
        program->release_array_label = internal_label(program);
    }
    if (offset >= 0) {
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)offset);
    }
    internal_call(program, program->release_array_label);
}

bool internal_linux32_drops(InternalProgram *program, const OwnerDrop *drop) {
    for (; drop != NULL; drop = drop->next) {
        int offset = internal_local(program, drop->symbol);
        if (offset < 0 || pointer_mode(drop->symbol->shape) != POINTER_OWNED) {
            return false;
        }
        internal_linux32_release(program, offset);
    }
    return true;
}

bool internal_linux32_return_value(InternalProgram *program, const Statement *statement) {
    const Expression *value = statement->return_value;
    bool array = program->function->return_type == TYPE_ARRAY;
    bool pair = array || internal_linux32_wide(program->function->return_type);
    if (value == NULL) {
        return internal_linux32_drops(program, statement->owner_drops);
    }
    if (!(array ? internal_linux32_array(program, value) : internal_linux32_value(program, value, program->function->return_type))) {
        return false;
    }
    if (statement->owner_drops != NULL) {
        internal_linux32_save(program, pair);
        if (!internal_linux32_drops(program, statement->owner_drops)) {
            return false;
        }
        internal_linux32_restore(program, pair);
    }
    return true;
}
#endif
