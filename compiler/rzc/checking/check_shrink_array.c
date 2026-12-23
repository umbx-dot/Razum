#include "checking/checking.h"

#include <string.h>

#include "common/diagnostics.h"

static bool is_library_source(const Function *function) {
    if (function == NULL) {
        return false;
    }
    if (function->is_library) {
        return true;
    }
    const char *path = function->source_path;
    return path != NULL &&
           (strstr(path, "/libraries/") != NULL || strstr(path, "\\libraries\\") != NULL ||
            strncmp(path, "libraries/", 10) == 0 || strncmp(path, "libraries\\", 10) == 0);
}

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

ValueType check_shrink_string(Checker *checker, Expression *call) {
    if (!is_library_source(checker->function)) {
        compile_error(call->line, call->column, "function 'shrink_string' is not declared");
    }
    if (call->call.arguments.count != 2) {
        compile_error(call->line, call->column, "shrink_string needs an owned char array and a new length");
    }
    Expression *array = LIST_AT(call->call.arguments, Expression, 0);
    Expression *length = LIST_AT(call->call.arguments, Expression, 1);
    if (check_expression(checker, array) != TYPE_ARRAY || pointer_mode(array->shape) != POINTER_OWNED ||
        array->shape->element->kind != TYPE_CHAR) {
        compile_error(array->line, array->column, "shrink_string needs an owned char array");
    }
    if (!is_integer(check_expression(checker, length))) {
        compile_error(length->line, length->column, "the new length must be an integer");
    }
    Shape *shape = new_shape(TYPE_ARRAY, call->line, call->column);
    shape->element = new_shape(TYPE_CHAR, call->line, call->column);
    shape->count = OWNED_STRING_COUNT;
    shape->pointer_mode = POINTER_OWNED;
    call->shape = shape;
    call->call.shrinks_array = true;
    return TYPE_ARRAY;
}
