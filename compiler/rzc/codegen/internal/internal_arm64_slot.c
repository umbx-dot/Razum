#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
int internal_arm64_slot(const Function *function, const Symbol *symbol) {
    int offset = 0;
    int parameters = function->parameters.count;
    for (int index = 0; index < parameters + function->locals.count; index++) {
        const Symbol *entry = index < parameters ? LIST_AT(function->parameters, Parameter, index)->symbol :
                                                   LIST_AT(function->locals, Symbol, index - parameters);
        if (!internal_arm64_scalar(entry->type)) {
            if (entry == symbol) {
                return -1;
            }
            continue;
        }
        int size = type_info(entry->type)->size;
        offset = (offset + size - 1) & -size;
        if (entry == symbol) {
            return offset;
        }
        offset += size;
    }
    return symbol == NULL ? (offset + 15) & -16 : -1;
}
#endif
