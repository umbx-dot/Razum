#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_slot(const Function *function, const Symbol *symbol) {
    int offset = 0;
    int parameters = function->parameters.count;
    for (int index = 0; index < parameters + function->locals.count; index++) {
        const Symbol *entry = index < parameters ? LIST_AT(function->parameters, Parameter, index)->symbol :
                                                   LIST_AT(function->locals, Symbol, index - parameters);
        int size = internal_arm64_storage(entry->shape, entry->is_reference);
        if (size < 0) {
            if (entry == symbol) {
                return -1;
            }
            continue;
        }
        if (entry->length_label != NULL) {
            size = 16;
        }
        int alignment = entry->is_reference || entry->length_label != NULL ? 8 : shape_alignment(entry->shape);
        offset = (offset + alignment - 1) & -alignment;
        if (size > ENCODER_ARM64_FRAME_MAX - offset) {
            return -1;
        }
        if (entry == symbol) {
            return offset;
        }
        offset += size;
    }
    return symbol == NULL ? (offset + 15) & -16 : -1;
}
#endif
