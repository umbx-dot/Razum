#include "checking/checking.h"
#include "checking/declaration_names.h"
#include "checking/ownership.h"

#include "common/diagnostics.h"

typedef struct {
    Checker *checker;
    Function *function;
} FunctionWork;

static void check_function_work(void *data) {
    FunctionWork *work = data;
    check_function(work->checker, work->function);
}

void check_program(Program *program, bool requires_main) {
    Checker checker = {0};
    checker.program = program;
    separate_prototypes(program);
#ifdef RAZUM_NATIVE_FRONTEND
    index_declaration_names(program);
#endif
    check_enums(program);
    declare_globals(program);
    check_structs(program);
    check_global_declarations(program);
    check_signatures(program, requires_main);
    program->signatures_ready = true;
    check_globals(program);
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (function->result == RESULT_PENDING) {
            infer_function_result(program, function, function->line, function->column);
        }
    }
    check_prototypes(program);
    for (int index = 0; index < program->functions.count; index++) {
        Function *function = LIST_AT(program->functions, Function, index);
        if (function->result != RESULT_RESOLVED) {
            FunctionWork work = {&checker, function};
            diagnostic_try(check_function_work, &work);
        }
    }
    if (diagnostic_count == 0) {
        check_reference_lifetimes(program);
    }
    if (diagnostic_count == 0) {
        check_ownership(program);
    }
    if (program->text_helpers != NULL) {
        for (int index = 0; index < program->text_helpers->structs.count; index++) {
            arena_list_push(&program->structs, program->text_helpers->structs.items[index]);
        }
        for (int index = 0; index < program->text_helpers->functions.count; index++) {
            arena_list_push(&program->functions, program->text_helpers->functions.items[index]);
        }
    }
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
}
