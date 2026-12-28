#include "checking/checking.h"
#include "syntax/native_scalar.h"
#include "checking/reference_lifetime.h"

#include "common/diagnostics.h"

static Shape *pointer_to(const Shape *element, int line, int column) {
    Shape *pointer = new_shape(TYPE_POINTER, line, column);
    pointer->element = element;
    return pointer;
}

static bool is_place(const Expression *expression) {
    return expression->kind == EXPRESSION_NAME || expression->kind == EXPRESSION_INDEX || expression->kind == EXPRESSION_DEREF ||
           (expression->kind == EXPRESSION_FIELD && !expression->field.is_length);
}

ValueType check_address(Checker *checker, Expression *expression) {
    Expression *operand = expression->unary.operand;
    check_any_expression(checker, operand);
    if (pointer_mode(operand->shape) != POINTER_RAW) {
        compile_error(expression->line, expression->column, "cannot take the address of a managed pointer binding");
    }
    if (operand->kind != EXPRESSION_FUNCTION && (!is_place(operand) || operand->type == TYPE_VOID)) {
        compile_error(expression->line, expression->column, "& needs a variable, element or field to point to");
    }
    if (operand->kind == EXPRESSION_FUNCTION) {
        expression->shape = operand->shape;
        return TYPE_FUNCTION;
    }
    if (operand->kind == EXPRESSION_NAME) {
        operand->name.symbol->address_taken = true;
    }
    ReferencePlace place = reference_place(operand);
    if (place.symbol != NULL && place.symbol->is_readonly) {
        compile_error(expression->line, expression->column, "cannot take a mutable pointer to localconst '%s'", place.symbol->name);
    }
    expose_reference_place(operand);
    expression->shape = pointer_to(operand->shape, expression->line, expression->column);
    return TYPE_POINTER;
}

ValueType check_deref(Checker *checker, Expression *expression) {
    Expression *operand = expression->unary.operand;
    check_expression(checker, operand);
    if (operand->type != TYPE_POINTER || operand->shape == NULL) {
        compile_error(expression->line, expression->column, "* needs a pointer, but this is %s", type_with_article(operand->type));
    }
    expression->shape = operand->shape->element;
    return expression->shape->kind;
}

ValueType check_new(Checker *checker, Expression *expression) {
    Shape *element = expression->allocation.element;
    resolve_shape(checker->program, element);
    if (owned_record(element)) {
        compile_error(expression->line, expression->column, "create a struct with owned fields in a local binding");
    }
    if (element->kind == TYPE_VOID || (element->kind == TYPE_ARRAY && element->count < 0)) {
        compile_error(expression->line, expression->column, "new needs a type with a size, not %s", describe_shape(element));
    }
    Expression *count = expression->allocation.count;
    if (count != NULL && !is_integer(check_expression(checker, count))) {
        compile_error(count->line, count->column, "the number of elements must be an integer, not %s", type_with_article(count->type));
    }
    if (expression->allocation.checked && count != NULL) {
        Shape *slice = new_shape(TYPE_ARRAY, expression->line, expression->column);
        slice->element = element;
        slice->count = -1;
        slice->pointer_mode = POINTER_OWNED;
        expression->shape = slice;
        if (checker->function != NULL) {
            checker->function->uses_new = true;
            checker->function->has_managed_values = true;
        }
        return TYPE_ARRAY;
    }
    expression->shape = pointer_to(element, expression->line, expression->column);
    if (checker->function != NULL) {
        checker->function->uses_new = true;
    }
    return TYPE_POINTER;
}

static void pin_shape_layout(const Shape *shape) {
    if (shape == NULL) {
        return;
    }
    if (shape->kind == TYPE_STRUCT && shape->structure != NULL && !shape->structure->layout_pinned) {
        shape->structure->layout_pinned = true;
        for (int i = 0; i < shape->structure->fields.count; i++) {
            pin_shape_layout(LIST_AT(shape->structure->fields, Field, i)->shape);
        }
    } else if (shape->element != NULL) {
        pin_shape_layout(shape->element);
    }
}

ValueType check_sizeof(Checker *checker, Expression *expression) {
    Shape *shape = expression->size_of;
    resolve_shape(checker->program, shape);
    if (shape->kind == TYPE_VOID || (shape->kind == TYPE_ARRAY && shape->count < 0)) {
        compile_error(expression->line, expression->column, "sizeof needs a type with a size, not %s", describe_shape(shape));
    }
    pin_shape_layout(shape);
    int size = shape_size(shape);
    expression->kind = EXPRESSION_INT;
    expression->int_literal.value = size;
    expression->int_literal.too_large = false;
    expression->int_literal.literal_type = TYPE_UNKNOWN;
    expression->shape = NULL;
    return TYPE_INT;
}

bool is_address_value(ValueType type) {
    return type == TYPE_POINTER || type == TYPE_FUNCTION;
}

bool pointers_compatible(const Expression *left, const Expression *right) {
#ifdef RAZUM_NATIVE_FRONTEND
    return rzc_compatible_addresses(left->type, (CheckTypeShape *)left->shape, right->type, (CheckTypeShape *)right->shape);
#else
    if (!is_address_value(left->type) || !is_address_value(right->type)) {
        return false;
    }
    if (left->shape == NULL || right->shape == NULL) {
        return true;
    }
    if (left->type != right->type) {
        return false;
    }
    return left->type == TYPE_FUNCTION ? same_shape(left->shape, right->shape) : same_shape(left->shape->element, right->shape->element);
#endif
}

Shape *function_shape(const Function *function, int line, int column) {
    Shape *shape = new_shape(TYPE_FUNCTION, line, column);
    shape->result = function->return_shape;
    for (int index = 0; index < function->parameters.count; index++) {
        const Parameter *parameter = LIST_AT(function->parameters, Parameter, index);
        if (parameter->type == TYPE_ARRAY && function->extern_dll != NULL) {
            compile_error(line, column, "'%s' is an extern function that takes an array, so it cannot be used as a function value; declare it with a pointer (%s *)",
                          function->name, describe_shape(parameter->shape->element));
        }
        arena_list_push(&shape->parameters, parameter->shape);
    }
    return shape;
}
