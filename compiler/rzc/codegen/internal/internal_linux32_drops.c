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
        const Shape *shape = drop->symbol->shape;
        int offset = internal_local(program, drop->symbol);
        if (offset < 0) {
            return false;
        }
        if (owned_record(shape)) {
            internal_linux32_record_owners(program, shape->structure, offset, false);
        } else if (pointer_mode(shape) == POINTER_OWNED) {
            internal_linux32_release(program, offset);
        } else {
            return false;
        }
    }
    return true;
}

bool internal_linux32_return_value(InternalProgram *program, const Statement *statement) {
    const Expression *value = statement->return_value;
    if (value == NULL) {
        return internal_linux32_drops(program, statement->owner_drops);
    }
    if (owned_record(program->function->return_shape)) {
        int destination = program->frame + program->linux32_temporary +
                          internal_linux32_call_saved(program->cpu) +
                          8 * (program->spills + program->function->parameters.count);
        if (value->kind == EXPRESSION_CALL) {
            return internal_linux32_call_into(program, value, destination, true) &&
                   internal_linux32_drops(program, statement->owner_drops);
        }
        int source = value->kind == EXPRESSION_NAME ? internal_local(program, value->name.symbol) : -1;
        if (source < 0) {
            return false;
        }
        internal_instruction(program, ENCODER_ADDRESS_STACK, ENCODER_RAX, (uint32_t)source);
        internal_instruction(program, ENCODER_MOV_REG32, ENCODER_RCX, ENCODER_RAX);
        internal_instruction(program, ENCODER_LOAD_STACK32, ENCODER_RAX, (uint32_t)destination);
        internal_linux32_copy(program, internal_linux32_storage(value->shape),
                              internal_linux32_alignment(value->shape) >= 4);
        internal_linux32_record_owners(program, value->shape->structure, source, true);
        return internal_linux32_drops(program, statement->owner_drops);
    }
    bool array = program->function->return_type == TYPE_ARRAY;
    bool pair = array || internal_linux32_wide(program->function->return_type);
    if (!(array ? internal_linux32_array(program, value) :
          internal_linux32_value(program, value, program->function->return_type))) {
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
