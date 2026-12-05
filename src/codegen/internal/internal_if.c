#include "codegen/internal/internal.h"

#ifdef RAZUM_INTERNAL_ENCODER
InternalFlow internal_if(InternalProgram *program, const Statement *statement) {
    int otherwise = internal_label(program);
    if (!internal_branch_false(program, statement->if_statement.condition, otherwise)) {
        return INTERNAL_UNSUPPORTED;
    }
    InternalFlow first = internal_statement(program, statement->if_statement.then_branch);
    if (first == INTERNAL_UNSUPPORTED) {
        return first;
    }
    if (statement->if_statement.else_branch == NULL) {
        internal_instruction(program, ENCODER_LABEL, otherwise, 0);
        return INTERNAL_CONTINUES;
    }
    int end = -1;
    if (first == INTERNAL_CONTINUES) {
        end = internal_label(program);
        internal_instruction(program, ENCODER_JUMP, end, 0);
    }
    internal_instruction(program, ENCODER_LABEL, otherwise, 0);
    InternalFlow second = internal_statement(program, statement->if_statement.else_branch);
    if (second == INTERNAL_UNSUPPORTED) {
        return second;
    }
    if (end >= 0) {
        internal_instruction(program, ENCODER_LABEL, end, 0);
    }
    return first == INTERNAL_RETURNS && second == INTERNAL_RETURNS ? INTERNAL_RETURNS : INTERNAL_CONTINUES;
}
#endif
