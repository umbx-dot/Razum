#include "checking/inferred_local.h"

void inferred_local_value(LocalRange *range, const Expression *value) {
    int64_t integer;
    if (inferred_local_integer(value, &integer)) {
        inferred_local_include(range, integer);
    } else if (value->kind == EXPRESSION_DOUBLE) {
        range->floating = true;
    } else if (value->kind == EXPRESSION_STRING) {
        range->wide_text |= !is_one_character_text(value);
    } else {
        range->unknown = true;
    }
}
