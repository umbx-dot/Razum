#include "codegen/codegen.h"

void emit_record_owners(FunctionContext *context, const Symbol *symbol, const StructType *structure, int base, bool clear) {
    for (int index = structure->fields.count - 1; index >= 0; index--) {
        const Field *field = LIST_AT(structure->fields, Field, index);
        int offset = base + field->offset;
        if (owned_record(field->shape)) {
            emit_record_owners(context, symbol, field->shape->structure, offset, clear);
        } else if (pointer_mode(field->shape) == POINTER_OWNED) {
            if (clear) {
                emit(context, "mov qword [rsp + %s + %d], 0", symbol->label, offset);
            } else {
                emit(context, "mov rcx, qword [rsp + %s + %d]", symbol->label, offset);
                emit(context, "call rz@release");
            }
        }
    }
}
