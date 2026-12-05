#include "checking/reference_lifetime.h"

ReferencePlace reference_place_offset(ReferencePlace place, int offset) {
    if (place.offset < 0 || offset < 0 || (int64_t)place.offset + offset > INT32_MAX) {
        place.offset = -1;
    } else {
        place.offset += offset;
    }
    return place;
}
