#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
int internal_condition(Operator op) {
    switch (op) {
        case OP_EQUAL: return ENCODER_EQUAL;
        case OP_NOT_EQUAL: return ENCODER_NOT_EQUAL;
        case OP_LESS: return ENCODER_LESS;
        case OP_LESS_EQUAL: return ENCODER_LESS_EQUAL;
        case OP_GREATER: return ENCODER_GREATER;
        case OP_GREATER_EQUAL: return ENCODER_GREATER_EQUAL;
        default: return -1;
    }
}
#endif
