#include "checking/checking.h"
#include "checking/reference_lifetime.h"

int reference_truth(const Expression *condition) {
    if (condition == NULL) {
        return 1;
    }
    const Expression *value = try_fold_integer(condition);
    return value != NULL && value->kind == EXPRESSION_INT ? value->int_literal.value != 0 : -1;
}
