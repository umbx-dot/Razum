#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
InternalFlow internal_loop(InternalProgram *program, const Statement *statement) {
    bool counted = statement->kind == STATEMENT_FOR;
    const Statement *initial = counted ? statement->for_statement.initial : NULL;
    const Statement *step = counted ? statement->for_statement.step : NULL;
    const Statement *body = counted ? statement->for_statement.body : statement->while_statement.body;
    const Expression *condition = counted ? statement->for_statement.condition : statement->while_statement.condition;
    if (initial != NULL && internal_statement(program, initial) != INTERNAL_CONTINUES) {
        return INTERNAL_UNSUPPORTED;
    }
    int start = internal_label(program);
    int end = internal_label(program);
    int next = step == NULL ? start : internal_label(program);
    internal_instruction(program, ENCODER_LABEL, start, 0);
    if (condition != NULL && !internal_branch_false(program, condition, end)) {
        return INTERNAL_UNSUPPORTED;
    }
    int previous_end = program->loop_end;
    int previous_next = program->loop_continue;
    program->loop_end = end;
    program->loop_continue = next;
    InternalFlow flow = internal_statement(program, body);
    program->loop_end = previous_end;
    program->loop_continue = previous_next;
    if (flow == INTERNAL_UNSUPPORTED) {
        return flow;
    }
    if (step != NULL) {
        internal_instruction(program, ENCODER_LABEL, next, 0);
        if (internal_statement(program, step) != INTERNAL_CONTINUES) {
            return INTERNAL_UNSUPPORTED;
        }
    }
    if (step != NULL || flow == INTERNAL_CONTINUES) {
        internal_instruction(program, ENCODER_JUMP, start, 0);
    }
    internal_instruction(program, ENCODER_LABEL, end, 0);
    return INTERNAL_CONTINUES;
}
#endif
