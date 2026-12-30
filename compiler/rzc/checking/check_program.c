#include "checking/checking.h"
#include "checking/declaration_names.h"
#include "checking/ownership.h"

#include "common/arena.h"
#include "common/diagnostics.h"

typedef struct {
    Checker *checker;
    Function *function;
} FunctionWork;

void enqueue_library_check(Program *program, Function *function) {
    if (function == NULL || !function->is_library || function->is_generic ||
        function->body_checked || function->check_queued || function->extern_dll != NULL || function->body == NULL) {
        return;
    }
    function->check_queued = true;
    arena_list_push(&program->pending_checks, function);
}

static void check_function_work(void *data) {
    FunctionWork *work = data;
    work->function->body_checked = true;
    check_function(work->checker, work->function);
}

static void wire_os_args(Program *program) {
    if (!program->uses_os_args) {
        return;
    }
    Function *main = find_function(program, "main");
    GlobalVariable *args_data = find_global(program, "__os_args_data");
    GlobalVariable *args_len = find_global(program, "__os_args_len");
    if (main == NULL || main->body == NULL || main->body->kind != STATEMENT_BLOCK ||
        args_data == NULL || args_len == NULL) {
        return;
    }
    int line = main->line;
    int col = main->column;
    Shape *str_shape = new_shape(TYPE_STRING, line, col);
    if (main->parameters.count == 0) {
        Shape *args_shape = new_shape(TYPE_ARRAY, line, col);
        args_shape->element = str_shape;
        args_shape->count = -1;
        Parameter *param = arena_alloc(sizeof *param);
        param->name = "@main_args";
        param->shape = args_shape;
        param->type = TYPE_ARRAY;
        param->line = line;
        param->column = col;
        Symbol *sym = arena_alloc(sizeof *sym);
        sym->name = "@main_args";
        sym->label = ".@main_args";
        sym->length_label = ".@main_args@length";
        sym->shape = args_shape;
        sym->type = TYPE_ARRAY;
        sym->kind = SYMBOL_PARAMETER;
        sym->index = 0;
        sym->size = 8;
        sym->is_reference = true;
        sym->line = line;
        sym->column = col;
        param->symbol = sym;
        arena_list_push(&main->parameters, param);
        arena_list_push(&main->declared, sym);
    }
    Symbol *args_sym = LIST_AT(main->parameters, Parameter, 0)->symbol;
    Expression *args_ref_1 = new_expression(EXPRESSION_NAME, line, col);
    args_ref_1->name.name = args_sym->name;
    args_ref_1->name.symbol = args_sym;
    args_ref_1->type = TYPE_ARRAY;
    args_ref_1->shape = args_sym->shape;
    Expression *len_field_1 = new_expression(EXPRESSION_FIELD, line, col);
    len_field_1->field.base = args_ref_1;
    len_field_1->field.name = "length";
    len_field_1->field.is_length = true;
    len_field_1->type = TYPE_INT;
    Expression *len_cast = new_expression(EXPRESSION_CAST, line, col);
    len_cast->cast.target = TYPE_LONG;
    len_cast->cast.shape = new_shape(TYPE_LONG, line, col);
    len_cast->cast.operand = len_field_1;
    len_cast->type = TYPE_LONG;
    Expression *len_target = new_expression(EXPRESSION_NAME, line, col);
    len_target->name.name = args_len->name;
    len_target->name.symbol = args_len->symbol;
    len_target->type = TYPE_LONG;
    len_target->shape = args_len->shape;
    Statement *set_len = new_statement(STATEMENT_ASSIGNMENT, line, col);
    set_len->assignment.target = len_target;
    set_len->assignment.value = len_cast;

    Expression *args_ref_2 = new_expression(EXPRESSION_NAME, line, col);
    args_ref_2->name.name = args_sym->name;
    args_ref_2->name.symbol = args_sym;
    args_ref_2->type = TYPE_ARRAY;
    args_ref_2->shape = args_sym->shape;
    Expression *len_field_2 = new_expression(EXPRESSION_FIELD, line, col);
    len_field_2->field.base = args_ref_2;
    len_field_2->field.name = "length";
    len_field_2->field.is_length = true;
    len_field_2->type = TYPE_INT;
    Expression *zero_cond = new_expression(EXPRESSION_INT, line, col);
    zero_cond->int_literal.value = 0;
    zero_cond->type = TYPE_INT;
    Expression *has_args = new_expression(EXPRESSION_BINARY, line, col);
    has_args->binary.operator = OP_GREATER;
    has_args->binary.operation = TYPE_INT;
    has_args->binary.left = len_field_2;
    has_args->binary.right = zero_cond;
    has_args->type = TYPE_BOOL;

    Expression *args_ref_3 = new_expression(EXPRESSION_NAME, line, col);
    args_ref_3->name.name = args_sym->name;
    args_ref_3->name.symbol = args_sym;
    args_ref_3->type = TYPE_ARRAY;
    args_ref_3->shape = args_sym->shape;
    Expression *zero_idx = new_expression(EXPRESSION_INT, line, col);
    zero_idx->int_literal.value = 0;
    zero_idx->type = TYPE_INT;
    Expression *first_arg = new_expression(EXPRESSION_INDEX, line, col);
    first_arg->index.base = args_ref_3;
    first_arg->index.index = zero_idx;
    first_arg->index.needs_bounds_check = false;
    first_arg->type = TYPE_STRING;
    first_arg->shape = str_shape;
    Expression *first_addr = new_expression(EXPRESSION_ADDRESS, line, col);
    first_addr->unary.operand = first_arg;
    first_addr->type = TYPE_POINTER;
    first_addr->shape = args_data->shape;
    Expression *data_target = new_expression(EXPRESSION_NAME, line, col);
    data_target->name.name = args_data->name;
    data_target->name.symbol = args_data->symbol;
    data_target->type = TYPE_POINTER;
    data_target->shape = args_data->shape;
    Statement *set_data = new_statement(STATEMENT_ASSIGNMENT, line, col);
    set_data->assignment.target = data_target;
    set_data->assignment.value = first_addr;
    Statement *guard = new_statement(STATEMENT_IF, line, col);
    guard->if_statement.condition = has_args;
    guard->if_statement.then_branch = set_data;

    PointerList body = {0};
    arena_list_push(&body, set_len);
    arena_list_push(&body, guard);
    for (int index = 0; index < main->body->block.count; index++) {
        arena_list_push(&body, main->body->block.items[index]);
    }
    main->body->block = body;
}

static void merge_helper_program(Program *program, Program *helpers) {
    if (helpers == NULL) {
        return;
    }
    for (int index = 0; index < helpers->structs.count; index++) {
        StructType *record = LIST_AT(helpers->structs, StructType, index);
        if (find_struct(program, record->name) == NULL) {
            arena_list_push(&program->structs, record);
        }
    }
    for (int index = 0; index < helpers->globals.count; index++) {
        GlobalVariable *variable = LIST_AT(helpers->globals, GlobalVariable, index);
        if (find_global(program, variable->name) == NULL) {
            arena_list_push(&program->globals, variable);
        }
    }
    for (int index = 0; index < helpers->constants.count; index++) {
        arena_list_push(&program->constants, helpers->constants.items[index]);
    }
    for (int index = 0; index < helpers->functions.count; index++) {
        Function *function = LIST_AT(helpers->functions, Function, index);
        if (!function->body_checked) {
            continue;
        }
        Function *existing = find_function(program, function->name);
        if (existing == NULL) {
            arena_list_push(&program->functions, function);
        } else if (!existing->body_checked) {
            for (int slot = 0; slot < program->functions.count; slot++) {
                if (program->functions.items[slot] == existing) {
                    program->functions.items[slot] = function;
                    break;
                }
            }
        }
    }
}

static void check_program_internal(Program *program, bool requires_main, const char *helper_entry) {
    Checker checker = {0};
    checker.program = program;
    separate_prototypes(program);
#ifdef RAZUM_NATIVE_FRONTEND
    index_declaration_names(program);
#endif
    check_enums(program);
    declare_globals(program);
    check_interfaces(program);
    check_tagged_enums(program);
    check_structs(program);
    infer_ownership(program);
    check_global_declarations(program);
    check_signatures(program, requires_main);
    program->signatures_ready = true;
    check_globals(program);
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_generic && !function->is_library && function->result == RESULT_PENDING) {
            infer_function_result(program, function, function->line, function->column);
        }
    }
    check_prototypes(program);
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_generic && (!function->is_library || function->is_exported) && !function->body_checked &&
            function->result != RESULT_RESOLVED) {
            FunctionWork work = {&checker, function};
            diagnostic_try(check_function_work, &work);
        }
    }
    if (helper_entry != NULL) {
        if (helper_entry[0] == '*') {
            for (int index = 0; index < program->functions.count; index++) {
                enqueue_library_check(program, LIST_AT(program->functions, Function, index));
            }
        } else {
            enqueue_library_check(program, find_function(program, helper_entry));
        }
    }
    for (int index = 0; index < program->globals.count; index++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if ((!variable->is_library || variable->is_exported) && variable->initial != NULL &&
            variable->initial->kind == EXPRESSION_FUNCTION) {
            enqueue_library_check(program, variable->initial->function_value);
        }
    }
    for (int cursor = 0; cursor < program->pending_checks.count; cursor++) {
        Function *function = LIST_AT(program->pending_checks, Function, cursor);
        if (!function->body_checked && function->result != RESULT_RESOLVED) {
            if (function->result == RESULT_PENDING) {
                infer_function_result(program, function, function->line, function->column);
            } else {
                FunctionWork work = {&checker, function};
                diagnostic_try(check_function_work, &work);
            }
        }
    }
    synthesize_interface_dispatches(program);
    for (int cursor = 0; cursor < program->pending_checks.count; cursor++) {
        Function *function = LIST_AT(program->pending_checks, Function, cursor);
        if (!function->body_checked && function->result != RESULT_RESOLVED) {
            if (function->result == RESULT_PENDING) {
                infer_function_result(program, function, function->line, function->column);
            } else {
                FunctionWork work = {&checker, function};
                diagnostic_try(check_function_work, &work);
            }
        }
    }
    int concrete = 0;
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (!function->is_generic) {
            program->functions.items[concrete++] = function;
        }
    }
    program->functions.count = concrete;
    int concrete_structs = 0;
    for (int index = 0; index < program->structs.count; index++) {
        StructType *structure = LIST_AT(program->structs, StructType, index);
        if (!structure->is_generic) {
            program->structs.items[concrete_structs++] = structure;
        }
    }
    program->structs.count = concrete_structs;
    wire_os_args(program);
    if (diagnostic_count == 0) {
        check_reference_lifetimes(program);
    }
    if (diagnostic_count == 0) {
        check_nil_safety(program);
    }
    if (diagnostic_count == 0) {
        check_ownership(program);
    }
    if (helper_entry == NULL && diagnostic_count == 0 && program->go_counter > 0) {
        check_go_races(program);
    }
    merge_helper_program(program, program->text_helpers);
    merge_helper_program(program, program->panic_helpers);
    merge_helper_program(program, program->go_helpers);
    program->declaration_names = NULL;
    int kept = 0;
    for (int index = 0; index < program->globals.count; index++) {
        GlobalVariable *variable = LIST_AT(program->globals, GlobalVariable, index);
        if (variable->is_const) {
            arena_list_push(&program->constants, variable);
        } else {
            program->globals.items[kept++] = variable;
        }
    }
    program->globals.count = kept;
    if (helper_entry == NULL && diagnostic_count == 0) {
        check_program_warnings(program, requires_main);
    }
}

void check_program(Program *program, bool requires_main) {
    check_program_internal(program, requires_main, NULL);
}

void check_helper_program(Program *program, const char *entry_name) {
    check_program_internal(program, false, entry_name);
}
