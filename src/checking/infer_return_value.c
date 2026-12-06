#include "checking/checking.h"

#include "common/diagnostics.h"

void infer_return_value(Checker *checker, Statement *statement) {
    Function *function = checker->function;
    Expression *value = statement->return_value;
    ValueType type = value == NULL ? TYPE_VOID : check_expression(checker, value);
    const EnumType *enumeration = value == NULL || value->shape == NULL ? NULL : value->shape->enumeration;
    if (value != NULL && owns_storage(value->shape)) {
        if (function->return_type != TYPE_UNKNOWN && !same_shape(function->return_shape, value->shape)) {
            compile_error(statement->line, statement->column, "'%s' has incompatible inferred return types", function->name);
        }
        *function->return_shape = *value->shape;
        function->return_type = type;
        function->managed_signature = true;
        function->has_managed_values = true;
        return;
    }
    if (type > TYPE_STRING) {
        compile_error(statement->line, statement->column, "'%s' needs an explicit return type for %s", function->name, type_name(type));
    }
    ValueType previous = function->return_type;
    if (previous != TYPE_UNKNOWN) {
        if (owns_storage(function->return_shape)) {
            compile_error(statement->line, statement->column, "'%s' has incompatible inferred return types", function->name);
        }
        if (function->return_shape->enumeration != enumeration) {
            compile_error(statement->line, statement->column, "'%s' has incompatible inferred return types", function->name);
        }
        if (widens(type, previous)) {
            return;
        }
        if (!widens(previous, type)) {
            if (widens(previous, TYPE_LONG) && widens(type, TYPE_LONG)) {
                type = TYPE_LONG;
            } else {
                compile_error(statement->line, statement->column, "'%s' has incompatible inferred return types %s and %s",
                              function->name, type_name(previous), type_name(type));
            }
        }
    }
    function->return_type = type;
    function->return_shape->kind = type;
    function->return_shape->enumeration = enumeration;
}
