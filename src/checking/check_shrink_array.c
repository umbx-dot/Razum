#include "checking/checking.h"

#include "common/diagnostics.h"

ValueType check_shrink_array(Checker *checker, Expression *call) {
    if (call->call.arguments.count != 2) {
        compile_error(call->line, call->column, "shrink_array needs an owned array and a new length");
    }
    Expression *array = LIST_AT(call->call.arguments, Expression, 0);
    Expression *length = LIST_AT(call->call.arguments, Expression, 1);
    if (check_expression(checker, array) != TYPE_ARRAY || pointer_mode(array->shape) != POINTER_OWNED) {
        compile_error(array->line, array->column, "shrink_array needs an owned array");
    }
    if (!is_integer(check_expression(checker, length))) {
        compile_error(length->line, length->column, "the new length must be an integer");
    }
    call->shape = array->shape;
    call->call.shrinks_array = true;
    return TYPE_ARRAY;
}
