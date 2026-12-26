#include "checking/checking.h"

#include "common/diagnostics.h"

static void require_literals(const Expression *initial) {
    if (initial->kind == EXPRESSION_LIST) {
        for (int index = 0; index < initial->list.count; index++) {
            require_literals(LIST_AT(initial->list, Expression, index));
        }
        return;
    }
    if (initial->kind == EXPRESSION_FUNCTION && initial->function_value->extern_dll != NULL) {
        compile_error(initial->line, initial->column,
                      "the address of extern function '%s' is only known when the program runs; set this global in main",
                      initial->function_value->name);
    }
    if (initial->kind != EXPRESSION_INT && initial->kind != EXPRESSION_DOUBLE && initial->kind != EXPRESSION_STRING &&
        initial->kind != EXPRESSION_FUNCTION) {
        compile_error(initial->line, initial->column,
                      "a global's initial value must be known when compiling: a literal such as 0, 1.5, 'a', true or \"text\", a const expression, or a { } list of them");
    }
}

static void fold_values(Expression *initial, TargetCPU cpu) {
    if (initial->kind == EXPRESSION_LIST) {
        for (int index = 0; index < initial->list.count; index++) {
            fold_values(LIST_AT(initial->list, Expression, index), cpu);
        }
        return;
    }
    Expression *folded = fold_constant(initial, cpu);
    if (folded != NULL) {
        *initial = *folded;
    }
}

static void check_initial(Program *program, GlobalVariable *variable) {
    Expression *initial = variable->initial;
    if (initial == NULL) {
        if (variable->type == TYPE_ARRAY && variable->shape->count < 0) {
            compile_error(variable->line, variable->column, "array '%s' needs a size or a { } list", variable->name);
        }
        return;
    }
    Checker checker = {0};
    checker.program = program;
    checker.scopes.program = program;
    check_initial_value(&checker, variable->shape, initial, variable->name);
    fold_values(initial, program->cpu);
    require_literals(initial);
}

typedef struct {
    Program *program;
    int index;
} GlobalWork;

static void infer_global_shape(Program *program, GlobalVariable *variable) {
    if (variable->shape->kind != TYPE_UNKNOWN) {
        return;
    }
    if (variable->initial == NULL) {
        compile_error(variable->line, variable->column, "global '%s' needs a type or an initial value", variable->name);
    }
    Checker checker = {0};
    checker.program = program;
    checker.scopes.program = program;
    if (variable->initial->kind == EXPRESSION_LIST && !variable->initial->is_format) {
        if (variable->initial->shape != NULL && variable->initial->shape->kind == TYPE_STRUCT) {
            variable->shape = (Shape *)variable->initial->shape;
            resolve_shape(program, variable->shape);
        } else {
            variable->shape = infer_collection_shape(&checker, variable->initial);
        }
    } else {
        ValueType type = check_expression(&checker, variable->initial);
        if (variable->initial->kind == EXPRESSION_INT && variable->initial->int_literal.literal_type == TYPE_UNKNOWN &&
            !variable->initial->int_literal.too_large) {
            type = TYPE_LONG;
        }
        Shape *shape = new_shape(type, variable->line, variable->column);
        if (type == variable->initial->type && variable->initial->shape != NULL) {
            *shape = *variable->initial->shape;
        }
        variable->shape = shape;
    }
    variable->type = variable->shape->kind;
    variable->symbol->shape = variable->shape;
    variable->symbol->type = variable->type;
}

static void check_global_declaration(void *data) {
    GlobalWork *work = data;
    Program *program = work->program;
    int index = work->index;
    {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        diagnostic_source_path = variable->source_path;
        if (variable->shape->kind == TYPE_UNKNOWN) {
            infer_global_shape(program, variable);
        } else {
            resolve_shape(program, variable->shape);
            variable->type = variable->shape->kind;
            variable->symbol->type = variable->type;
        }
        if (owned_record(variable->shape)) {
            compile_error(variable->line, variable->column, "a struct with owned fields must be a local binding");
        }
        if (variable->type == TYPE_VOID) {
            compile_error(variable->line, variable->column, "a variable cannot be void");
        }
        if (find_global(program, variable->name) != variable) {
            compile_error(variable->line, variable->column, "global '%s' is declared twice", variable->name);
        }
        variable->declaration_checked = true;
    }
}

static void check_global(void *data) {
    GlobalWork *work = data;
    GlobalVariable *variable = LIST_AT(work->program->globals, GlobalVariable, work->index);
    if (!variable->declaration_checked) {
        return;
    }
    diagnostic_source_path = variable->source_path;
    if (variable->is_const) {
        resolve_global_constant(work->program, variable);
    } else {
        check_initial(work->program, variable);
    }
}

void check_global_declarations(Program *program) {
    for (int index = 0; index < program->globals.count; index++) {
        GlobalWork work = {program, index};
        diagnostic_try(check_global_declaration, &work);
    }
}

void check_globals(Program *program) {
    for (int index = 0; index < program->globals.count; index++) {
        GlobalWork work = {program, index};
        diagnostic_try(check_global, &work);
    }
}
