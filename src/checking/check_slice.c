#include "checking/checking.h"

#include "common/diagnostics.h"

ValueType check_slice(Checker *checker, Expression *call) {
    if (call->call.arguments.count != 3) {
        compile_error(call->line, call->column, "slice takes an array name, a start index and a length");
    }
    Expression *array = LIST_AT(call->call.arguments, Expression, 0);
    if (check_expression(checker, array) != TYPE_ARRAY ||
        (array->kind != EXPRESSION_NAME && !(array->kind == EXPRESSION_FIELD && managed_array(array->shape)))) {
        compile_error(array->line, array->column, "slice needs a named array");
    }
    for (int index = 1; index < 3; index++) {
        Expression *bound = LIST_AT(call->call.arguments, Expression, index);
        if (!is_integer(check_expression(checker, bound))) {
            compile_error(bound->line, bound->column, "slice start and length must be integers");
        }
    }
    Shape *shape = new_shape(TYPE_ARRAY, call->line, call->column);
    shape->count = -1;
    shape->element = array->shape->element;
    shape->pointer_mode = pointer_mode(array->shape) == POINTER_SHARED ? POINTER_SHARED : POINTER_EXCLUSIVE;
    call->shape = shape;
    call->call.is_slice = true;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_ARRAY;
}
