#include "codegen/codegen.h"

bool index_range_covers(const IndexRange *range, const Expression *access) {
    const Expression *index = access->index.index;
    const Expression *array = access->index.base;
    if (index->kind != EXPRESSION_NAME) {
        return false;
    }
    for (; range != NULL; range = range->outer) {
        if (range->index == index->name.symbol &&
            ((range->array != NULL && array->kind == EXPRESSION_NAME && range->array == array->name.symbol) ||
             (range->limit >= 0 && array->shape->count >= range->limit))) {
            return true;
        }
    }
    return false;
}
