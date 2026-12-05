#include "checking/checking.h"
#include "checking/reference_lifetime.h"

ReferencePlace reference_place(const Expression *place) {
    switch (place->kind) {
        case EXPRESSION_NAME:
            return (ReferencePlace){.symbol = place->name.symbol};
        case EXPRESSION_FIELD: {
            const Expression *base = place->field.base;
            if (base->type != TYPE_STRUCT || place->field.is_length) {
                break;
            }
            ReferencePlace root = reference_place(base);
            if (root.symbol != NULL && root.offset >= 0) {
                int64_t offset = (int64_t)root.offset + place->field.field->offset;
                root.offset = offset <= INT32_MAX ? (int)offset : -1;
            }
            return root;
        }
        case EXPRESSION_INDEX: {
            const Expression *base = place->index.base;
            if (base->type != TYPE_ARRAY) {
                break;
            }
            ReferencePlace root = reference_place(base);
            if (root.symbol == NULL || root.offset < 0) {
                return root;
            }
            const Expression *index = place->index.index;
            const Expression *value = index->kind == EXPRESSION_INT ? index : try_fold_integer(index);
            unsigned width = (unsigned)shape_size(place->shape);
            if (value == NULL || value->kind != EXPRESSION_INT || value->int_literal.too_large ||
                width == 0 || (uint64_t)value->int_literal.value > (uint64_t)(INT32_MAX - root.offset) / width) {
                root.offset = -1;
            } else {
                root.offset += (int)value->int_literal.value * (int)width;
            }
            return root;
        }
        default:
            break;
    }
    return (ReferencePlace){0};
}
