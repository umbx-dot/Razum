#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include <limits.h>

#include "common/arena.h"

bool internal_arm64_global(InternalProgram *program, const Symbol *symbol) {
    for (int index = 0; index < program->globals.count; index++) {
        const InternalGlobal *global = LIST_AT(program->globals, InternalGlobal, index);
        if (global->symbol == symbol) {
            internal_instruction_extra(program, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill);
            return true;
        }
    }
    const GlobalVariable *source = symbol->global;
    int bytes = internal_arm64_storage(source->shape, false);
    bool zero_fill = source->initial == NULL && source->type != TYPE_STRING;
    size_t length = zero_fill ? program->arm64_zero_fill : program->writable.length;
    if (bytes < 0 || bytes > INT_MAX - 16 || length > (size_t)(INT_MAX - bytes - 16)) {
        return false;
    }
    size_t alignment = (size_t)shape_alignment(source->shape);
    size_t padding = (0 - length) & (alignment - 1);
    size_t size = bytes == 0 ? 1 : (size_t)bytes;
    if (zero_fill) {
        program->arm64_zero_fill += size + padding;
    } else {
        char *data = arena_alloc(size + padding);
        if (!internal_arm64_global_value(program, data + padding, (uint32_t)(length + padding), source->shape, source->initial)) {
            return false;
        }
        text_append_bytes(&program->writable, data, size + padding);
    }
    InternalGlobal *global = arena_alloc(sizeof *global);
    *global = (InternalGlobal){.symbol = symbol, .offset = (uint32_t)(length + padding), .zero_fill = zero_fill};
    list_push(&program->globals, global);
    internal_instruction_extra(program, ENCODER_ARM64_GLOBAL_ADDRESS, ENCODER_RAX, global->offset, global->zero_fill);
    return true;
}
#endif
