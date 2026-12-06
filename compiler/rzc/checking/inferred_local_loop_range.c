#include "checking/inferred_local.h"

void inferred_local_loop_range(LocalRange *range, const LocalLoopRange *loop, const char *name) {
    if (loop->steps == 0 || range->unknown) {
        return;
    }
    const Expression *condition = loop->condition;
    if (loop->steps != 1 || loop->other_write || condition == NULL || condition->kind != EXPRESSION_BINARY) {
        range->unknown = true;
        return;
    }
    Operator comparison = condition->binary.operator;
    const Expression *limit = condition->binary.right;
    if (!inferred_local_is_name(condition->binary.left, name)) {
        if (!inferred_local_is_name(condition->binary.right, name)) {
            range->unknown = true;
            return;
        }
        limit = condition->binary.left;
        switch (comparison) {
            case OP_LESS: comparison = OP_GREATER; break;
            case OP_LESS_EQUAL: comparison = OP_GREATER_EQUAL; break;
            case OP_GREATER: comparison = OP_LESS; break;
            case OP_GREATER_EQUAL: comparison = OP_LESS_EQUAL; break;
            default: break;
        }
    }
    bool increasing = loop->delta >= 0;
    bool direction_matches = increasing ? comparison == OP_LESS || comparison == OP_LESS_EQUAL :
                                            comparison == OP_GREATER || comparison == OP_GREATER_EQUAL;
    int64_t value;
    int64_t boundary;
    int64_t overshoot = loop->delta;
    if (comparison == OP_LESS && overshoot > 0) {
        overshoot--;
    } else if (comparison == OP_GREATER && overshoot < 0) {
        overshoot++;
    }
    if (!direction_matches || !inferred_local_integer(limit, &value) || !inferred_local_add(value, overshoot, &boundary)) {
        range->unknown = true;
        return;
    }
    if (loop->do_first && range->has_integer) {
        int64_t first;
        int64_t edge = increasing ? range->maximum : range->minimum;
        if (!inferred_local_add(edge, loop->delta, &first)) {
            range->unknown = true;
            return;
        }
        inferred_local_include(range, first);
    }
    inferred_local_include(range, boundary);
}
