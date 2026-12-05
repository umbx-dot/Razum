#include "checking/inferred_local.h"

bool inferred_local_add(int64_t first, int64_t next, int64_t *result) {
    if ((next >= 0 && first > INT64_MAX - next) || (next < 0 && first < INT64_MIN - next)) {
        return false;
    }
    *result = first + next;
    return true;
}
