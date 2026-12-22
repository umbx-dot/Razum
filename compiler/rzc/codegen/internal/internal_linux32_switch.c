#include "codegen/internal/internal.h"

#ifdef RAZUM_LINUX32_ENCODER
#include "analysis/analysis.h"
#include "common/arena.h"

InternalFlow internal_linux32_switch(InternalProgram *program, const Statement *statement) {
    const Expression *selector = statement->switch_statement.value;
    if (!internal_linux32_scalar(selector->type) || !internal_linux32_expression(program, selector)) {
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
            uint32_t bits = (uint32_t)LIST_AT(entry->values, Expression, choice)->int_literal.value;
            if (is_integer(selector->type) && type_info(selector->type)->size < 4) {
                const TypeInfo *info = type_info(selector->type);
                if (info->size == 1) {
                    bits = info->is_signed ? (uint32_t)(int32_t)(int8_t)bits : (bits & 0xffU);
                } else {
                    bits = info->is_signed ? (uint32_t)(int32_t)(int16_t)bits : (bits & 0xffffU);
                }
            }
            internal_instruction(program, ENCODER_MOV_IMM, ENCODER_RCX, bits);
            internal_instruction(program, ENCODER_CMP_REG32, ENCODER_RCX, ENCODER_RAX);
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
