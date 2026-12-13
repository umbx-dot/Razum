#include "codegen/internal/internal.h"

#ifdef RAZUM_ARM64_ENCODER
#include "analysis/analysis.h"
#include "common/arena.h"

InternalFlow internal_arm64_switch(InternalProgram *program, const Statement *statement) {
    if (!internal_arm64_expression(program, statement->switch_statement.value)) {
        return INTERNAL_UNSUPPORTED;
    }
    PointerList cases = statement->switch_statement.cases;
    int *labels = arena_alloc((size_t)cases.count * sizeof *labels);
    int end = internal_label(program);
    int otherwise = end;
    for (int index = 0; index < cases.count; index++) {
        const SwitchCase *entry = LIST_AT(cases, SwitchCase, index);
        labels[index] = internal_label(program);
        if (entry->is_default) {
            otherwise = labels[index];
        }
        for (int choice = 0; choice < entry->values.count; choice++) {
            int64_t value = LIST_AT(entry->values, Expression, choice)->int_literal.value;
            if (value >= -4095 && value <= 4095) {
                internal_instruction(program, ENCODER_CMP_IMM8, ENCODER_RAX, (uint32_t)value);
            } else {
                internal_arm64_immediate(program, ENCODER_RCX, (uint64_t)value);
                internal_instruction(program, ENCODER_CMP_REG64, ENCODER_RAX, ENCODER_RCX);
            }
            internal_instruction(program, ENCODER_JUMP_IF, labels[index], ENCODER_EQUAL);
        }
    }
    internal_instruction(program, ENCODER_JUMP, otherwise, 0);
    int previous_end = program->loop_end;
    program->loop_end = end;
    for (int index = 0; index < cases.count; index++) {
        internal_instruction(program, ENCODER_LABEL, labels[index], 0);
        InternalFlow flow = internal_statement(program, LIST_AT(cases, SwitchCase, index)->body);
        if (flow == INTERNAL_UNSUPPORTED) {
            program->loop_end = previous_end;
            return flow;
        }
        if (flow == INTERNAL_CONTINUES && index + 1 < cases.count) {
            internal_instruction(program, ENCODER_JUMP, end, 0);
        }
    }
    program->loop_end = previous_end;
    internal_instruction(program, ENCODER_LABEL, end, 0);
    return always_returns(statement) ? INTERNAL_RETURNS : INTERNAL_CONTINUES;
}
#endif
