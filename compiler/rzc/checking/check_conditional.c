#include "checking/checking.h"
#include "syntax/native_scalar.h"

#include "common/diagnostics.h"

static void incompatible_addresses(const Expression *expression, const Expression *left, const Expression *right) {
    compile_error(expression->line, expression->column, "both sides of ? : need compatible pointer types, found %s and %s",
                  left->shape == NULL ? "null" : describe_shape(left->shape),
                  right->shape == NULL ? "null" : describe_shape(right->shape));
}

ValueType check_conditional(Checker *checker, Expression *expression) {
    check_condition(checker, expression->conditional.condition, "a ? : condition");
    Expression *when_true = expression->conditional.when_true;
    Expression *when_false = expression->conditional.when_false;
    PointerList *previous = checker->hoist_target;
    checker->hoist_target = NULL;
    check_expression(checker, when_true);
    check_expression(checker, when_false);
    checker->hoist_target = previous;
    char_beside_integer(when_true, when_false);
    char_beside_integer(when_false, when_true);
    ValueType left = when_true->type;
    ValueType right = when_false->type;
#ifdef RAZUM_NATIVE_FRONTEND
    CheckStoreValue yes = store_value(when_true);
    CheckStoreValue no = store_value(when_false);
    CheckTypeShape *shape = NULL;
    ValueType result = (ValueType)rzc_conditional_type(&yes, &no, &shape);
    if (result != TYPE_UNKNOWN) {
        expression->shape = (Shape *)shape;
        return result;
    }
#else
    if (pointers_compatible(when_true, when_false)) {
        PointerMode first = pointer_mode(when_true->shape);
        PointerMode second = pointer_mode(when_false->shape);
        if (first == second) {
            expression->shape = when_true->shape != NULL ? when_true->shape : when_false->shape;
        } else if (first == POINTER_OWNED && when_false->kind == EXPRESSION_NEW && when_false->allocation.count == NULL) {
            expression->shape = when_true->shape;
        } else if (second == POINTER_OWNED && when_true->kind == EXPRESSION_NEW && when_true->allocation.count == NULL) {
            expression->shape = when_false->shape;
        } else {
            incompatible_addresses(expression, when_true, when_false);
        }
        return left == TYPE_FUNCTION || right == TYPE_FUNCTION ? TYPE_FUNCTION : TYPE_POINTER;
    }
    if (left == TYPE_ARRAY && right == TYPE_ARRAY && pointer_mode(when_true->shape) == POINTER_OWNED &&
        same_shape(when_true->shape, when_false->shape)) {
        expression->shape = when_true->shape;
        return TYPE_ARRAY;
    }
    if (left == right && !is_address_value(left) && !is_aggregate(left)) {
        bool same_enum = when_true->shape != NULL && when_false->shape != NULL && when_true->shape->enumeration != NULL &&
                         when_true->shape->enumeration == when_false->shape->enumeration;
        if (same_enum) {
            expression->shape = when_true->shape;
        }
        return left;
    }
#endif
    if ((left == TYPE_STRING && right == TYPE_POINTER && when_false->shape == NULL) ||
        (right == TYPE_STRING && left == TYPE_POINTER && when_true->shape == NULL)) {
        return TYPE_STRING;
    }
    if (is_address_value(left) && is_address_value(right)) {
        incompatible_addresses(expression, when_true, when_false);
    }
    if (is_numeric(left) && is_numeric(right)) {
        return operation_type(when_true, when_false, expression->line, expression->column, "? :");
    }
    compile_error(expression->line, expression->column, "both sides of ? : must have one type, not %s and %s",
                  type_with_article(left), type_with_article(right));
}
