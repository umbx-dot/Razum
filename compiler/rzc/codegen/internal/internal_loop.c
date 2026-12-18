#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
#include "analysis/analysis.h"
#include "codegen/codegen.h"

InternalFlow internal_loop(InternalProgram *program, const Statement *statement) {
    bool counted = statement->kind == STATEMENT_FOR;
    bool post_test = statement->kind == STATEMENT_DO;
    const Statement *initial = counted ? statement->for_statement.initial : NULL;
    const Statement *step = counted ? statement->for_statement.step : NULL;
    const Statement *body = counted ? statement->for_statement.body : statement->while_statement.body;
    const Expression *condition = counted ? statement->for_statement.condition : statement->while_statement.condition;
    if (initial != NULL && internal_statement(program, initial) != INTERNAL_CONTINUES) {
        return INTERNAL_UNSUPPORTED;
    }
    int start = internal_label(program);
    int end = internal_label(program);
    int next = step == NULL && !post_test ? start : internal_label(program);
    internal_instruction(program, ENCODER_LABEL, start, 0);
    if (!post_test && condition != NULL && !internal_branch_false(program, condition, end)) {
        return INTERNAL_UNSUPPORTED;
    }
    int previous_end = program->loop_end;
    int previous_next = program->loop_continue;
    program->loop_end = end;
    program->loop_continue = next;
    IndexRange range = {.outer = program->index_range};
    if ((program->cpu == TARGET_CPU_ARM64 || program->cpu == TARGET_CPU_RISCV64) &&
        program->optimize && counted && plan_index_range(&range, statement)) {
        program->index_range = &range;
    }
    InternalFlow flow = internal_statement(program, body);
    program->index_range = range.outer;
    program->loop_end = previous_end;
    program->loop_continue = previous_next;
    if (flow == INTERNAL_UNSUPPORTED) {
        return flow;
    }
    if (post_test) {
        internal_instruction(program, ENCODER_LABEL, next, 0);
        if (!internal_branch_false(program, condition, end)) {
            return INTERNAL_UNSUPPORTED;
        }
    } else if (step != NULL) {
        internal_instruction(program, ENCODER_LABEL, next, 0);
        if (internal_statement(program, step) != INTERNAL_CONTINUES) {
            return INTERNAL_UNSUPPORTED;
        }
    }
    if (post_test || step != NULL || flow == INTERNAL_CONTINUES) {
        internal_instruction(program, ENCODER_JUMP, start, 0);
    }
    internal_instruction(program, ENCODER_LABEL, end, 0);
    if (program->cpu == TARGET_CPU_ARM64 && always_returns(statement)) {
        return INTERNAL_RETURNS;
    }
    return INTERNAL_CONTINUES;
}
#endif
