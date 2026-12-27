#include "checking/checking.h"

#include "common/diagnostics.h"

ValueType check_slice_literal(Checker *checker, Expression *list) {
    Shape *shape = (Shape *)list->shape;
    resolve_shape(checker->program, shape);
    if (shape->kind != TYPE_ARRAY || shape->count >= 0 || shape->element == NULL) {
        compile_error(list->line, list->column, "invalid slice literal type");
    }
    if (is_aggregate(shape->element->kind)) {
        compile_error(list->line, list->column, "slice literals currently support scalar, pointer, and string elements");
    }
    for (int i = 0; i < list->list.count; i++) {
        Expression *item = LIST_AT(list->list, Expression, i);
        check_store(checker, (Shape *)shape->element, item, "slice element");
        if (shape->element->kind == TYPE_STRING && owned_string(item->shape)) {
            hoist_owned_temporary(checker, item);
        }
    }
    shape->pointer_mode = POINTER_OWNED;
    list->type = TYPE_ARRAY;
    list->shape = shape;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_ARRAY;
}

ValueType check_append(Checker *checker, Expression *call) {
    if (call->call.arguments.count < 2) {
        compile_error(call->line, call->column, "append takes a slice and at least one value, as in append(s, x)");
    }
    Expression *base = LIST_AT(call->call.arguments, Expression, 0);
    if (check_expression(checker, base) != TYPE_ARRAY || base->shape == NULL || base->shape->element == NULL) {
        compile_error(base->line, base->column, "append needs a slice or array as its first argument");
    }
    const Shape *elem = base->shape->element;
    if (is_aggregate(elem->kind)) {
        compile_error(call->line, call->column, "append currently supports scalar, pointer, and string elements");
    }
    for (int i = 1; i < call->call.arguments.count; i++) {
        Expression *item = LIST_AT(call->call.arguments, Expression, i);
        check_store(checker, (Shape *)elem, item, "append value");
        if (elem->kind == TYPE_STRING && owned_string(item->shape)) {
            hoist_owned_temporary(checker, item);
        }
    }
    Shape *shape = new_shape(TYPE_ARRAY, call->line, call->column);
    shape->count = -1;
    shape->element = elem;
    shape->pointer_mode = POINTER_OWNED;
    call->shape = shape;
    call->type = TYPE_ARRAY;
    call->call.is_append = true;
    if (checker->function != NULL) {
        checker->function->has_managed_values = true;
    }
    return TYPE_ARRAY;
}
