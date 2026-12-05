#include "checking/inferred_local.h"

void inferred_local_include(LocalRange *range, int64_t value) {
    if (!range->has_integer || value < range->minimum) {
        range->minimum = value;
    }
    if (!range->has_integer || value > range->maximum) {
        range->maximum = value;
    }
    range->has_integer = true;
}
