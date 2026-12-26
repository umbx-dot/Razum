#include "checking/lower_go_internal.h"
#include "checking/declaration_names.h"

#include <stddef.h>

#include "common/arena.h"
#include "common/diagnostics.h"

void lower_go_register_function(Program *program, Function *function) {
    arena_list_push(&program->functions, function);
#ifdef RAZUM_NATIVE_FRONTEND
    if (program->declaration_names != NULL) {
        DeclarationNames *names = (DeclarationNames *)program->declaration_names;
        index_appended_declaration(&names->functions, &program->functions, offsetof(Function, name));
    }
#endif
}

void lower_go_register_struct(Program *program, StructType *record) {
    arena_list_push(&program->structs, record);
#ifdef RAZUM_NATIVE_FRONTEND
    if (program->declaration_names != NULL) {
        DeclarationNames *names = (DeclarationNames *)program->declaration_names;
        index_appended_declaration(&names->structs, &program->structs, offsetof(StructType, name));
    }
#endif
}

void lower_go_check_synthesized_body(void *data) {
    Checker *checker = data;
    checker->function->body_checked = true;
    check_function(checker, checker->function);
}

Expression *lower_go_make_name_expr(const char *name, int line, int col) {
    Expression *expr = new_expression(EXPRESSION_NAME, line, col);
    expr->name.name = name;
    return expr;
}

Expression *lower_go_make_field_expr(Expression *base, const char *field, int line, int col) {
    Expression *expr = new_expression(EXPRESSION_FIELD, line, col);
    expr->field.base = base;
    expr->field.name = field;
    return expr;
}

Shape *lower_go_packed_field_shape(const Shape *param_shape, const Expression *arg, int line, int col) {
    if (param_shape->kind == TYPE_STRUCT) {
        Shape *ptr = new_shape(TYPE_POINTER, line, col);
        ptr->element = clone_shape(param_shape);
        return ptr;
    }
    if (param_shape->kind == TYPE_ARRAY) {
        if (arg->type == TYPE_POINTER && arg->shape == NULL) {
            return NULL;
        }
        compile_error(arg->line, arg->column, "cannot pass a slice directly to 'go'; pass a pointer or scalar instead");
    }
    Shape *copy = clone_shape(param_shape);
    copy->pointer_mode = POINTER_RAW;
    return copy;
}
